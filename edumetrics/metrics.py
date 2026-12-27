"""
Metric computations for students, teachers, curriculum, and equity.

Every public function takes a validated District and returns plain
dicts/lists so reports can be rendered as text, JSON, or CSV without
touching the math.
"""

from __future__ import annotations

from statistics import mean
from typing import Any, Dict, Iterable, List, Optional

from edumetrics.models import (
    CHRONIC_ABSENCE_THRESHOLD,
    District,
    EducationDataError,
    Student,
    SUBGROUPS,
    SUBJECTS,
)


class MetricsError(EducationDataError):
    """Raised when a metric cannot be computed from the given data."""


# --------------------------------------------------------------------------
# Student metrics
# --------------------------------------------------------------------------

def attendance_rate(students: Iterable[Student]) -> float:
    """Average daily attendance across `students` (0.0 - 1.0)."""
    students = list(students)
    if not students:
        raise MetricsError("attendance_rate needs at least one student")
    present = sum(s.days_present for s in students)
    enrolled = sum(s.days_enrolled for s in students)
    return present / enrolled


def chronic_absentee_rate(students: Iterable[Student]) -> float:
    """Share of students under the 90% attendance threshold."""
    students = list(students)
    if not students:
        raise MetricsError("chronic_absentee_rate needs at least one student")
    flagged = sum(1 for s in students if s.chronically_absent)
    return flagged / len(students)


def proficiency_rate(students: Iterable[Student], subject: str) -> float:
    """Share of tested students scoring MCAP level 3 or 4 in `subject`."""
    if subject not in SUBJECTS:
        raise MetricsError(f"unknown subject {subject!r}; choose from {SUBJECTS}")
    tested = [s for s in students if subject in s.assessments]
    if not tested:
        raise MetricsError(f"no assessment results for {subject}")
    proficient = sum(1 for s in tested if s.assessments[subject].proficient)
    return proficient / len(tested)


def growth_percentiles(district: District, subject: str) -> Dict[str, float]:
    """
    Rank each student's pre->post growth against district peers.

    Returns student_id -> percentile (0-100). Median growth is the 50th
    percentile, mirroring how Maryland reports student growth.
    """
    if subject not in SUBJECTS:
        raise MetricsError(f"unknown subject {subject!r}")
    deltas = [
        (student.student_id, student.assessments[subject].growth)
        for student in district.students.values()
        if subject in student.assessments
    ]
    if len(deltas) < 2:
        raise MetricsError(f"need at least two {subject} results for percentiles")
    deltas.sort(key=lambda pair: pair[1])
    last_index = len(deltas) - 1
    return {
        student_id: round(100.0 * position / last_index, 1)
        for position, (student_id, _growth) in enumerate(deltas)
    }


# --------------------------------------------------------------------------
# Teacher metrics
# --------------------------------------------------------------------------

def teacher_effectiveness(district: District, teacher_id: str) -> Dict[str, Any]:
    """
    Composite teacher score.

      50%  median growth percentile of the teacher's students
      30%  evaluation score (Danielson 1-4, normalized)
      20%  professional development hours (capped at 40)

    Returns the composite (0-1), the rating band, and each input.
    """
    if teacher_id not in district.teachers:
        raise MetricsError(f"unknown teacher {teacher_id!r}")
    teacher = district.teachers[teacher_id]
    percentiles = growth_percentiles(district, teacher.subject)

    student_ids = {
        enrollment.student_id
        for section in district.sections_taught_by(teacher_id)
        for enrollment in district.enrollments_in(section.section_id)
    }
    growth_values = [percentiles[sid] for sid in student_ids if sid in percentiles]
    if not growth_values:
        raise MetricsError(f"teacher {teacher_id} has no scored students")

    growth_values.sort()
    middle = len(growth_values) // 2
    if len(growth_values) % 2:
        median_growth = growth_values[middle]
    else:
        median_growth = (growth_values[middle - 1] + growth_values[middle]) / 2

    growth_component = median_growth / 100.0
    evaluation_component = (teacher.evaluation_score - 1.0) / 3.0
    pd_component = min(teacher.pd_hours, 40.0) / 40.0
    composite = round(
        0.5 * growth_component + 0.3 * evaluation_component + 0.2 * pd_component, 3
    )

    if composite >= 0.75:
        rating = "Highly Effective"
    elif composite >= 0.55:
        rating = "Effective"
    elif composite >= 0.40:
        rating = "Developing"
    else:
        rating = "Needs Improvement"

    return {
        "teacher_id": teacher_id,
        "name": teacher.name,
        "school_id": teacher.school_id,
        "subject": teacher.subject,
        "certified": teacher.certified,
        "years_experience": teacher.years_experience,
        "students_scored": len(growth_values),
        "median_growth_percentile": round(median_growth, 1),
        "evaluation_score": teacher.evaluation_score,
        "pd_hours": teacher.pd_hours,
        "composite": composite,
        "rating": rating,
    }


def teacher_report(district: District, school_id: Optional[str] = None) -> List[Dict[str, Any]]:
    """Effectiveness rows for every teacher (optionally one school), best first."""
    teachers = (
        district.teachers_at(school_id) if school_id else list(district.teachers.values())
    )
    if school_id is not None and not teachers:
        raise MetricsError(f"no teachers found for school {school_id!r}")
    rows = [teacher_effectiveness(district, teacher.teacher_id) for teacher in teachers]
    rows.sort(key=lambda row: row["composite"], reverse=True)
    return rows


# --------------------------------------------------------------------------
# Curriculum metrics
# --------------------------------------------------------------------------

def curriculum_audit(district: District) -> List[Dict[str, Any]]:
    """
    Per-course curriculum health.

      coverage   taught standards / required standards
      alignment  assessed standards that were actually taught / assessed
      pacing     actual days vs planned days across units
      pass_rate  enrollments earning >= 60 in sections of this course
    """
    rows: List[Dict[str, Any]] = []
    for course in district.courses.values():
        required = course.required_standards()
        taught = course.taught_standards()
        assessed = course.assessed_standards()
        if not required:
            raise MetricsError(f"course {course.course_id} has no required standards")
        coverage = len(taught & required) / len(required)
        alignment = (len(assessed & taught) / len(assessed)) if assessed else 0.0
        planned = sum(unit.planned_days for unit in course.units)
        actual = sum(unit.actual_days for unit in course.units)

        grades = [
            enrollment.final_grade
            for section in district.sections.values()
            if section.course_id == course.course_id
            for enrollment in district.enrollments_in(section.section_id)
        ]
        pass_rate = (sum(1 for g in grades if g >= 60) / len(grades)) if grades else 0.0

        rows.append(
            {
                "course_id": course.course_id,
                "title": course.title,
                "subject": course.subject,
                "standards_required": len(required),
                "standards_taught": len(taught & required),
                "coverage": round(coverage, 3),
                "assessment_alignment": round(alignment, 3),
                "planned_days": planned,
                "actual_days": actual,
                "pacing_variance_days": actual - planned,
                "enrollment_count": len(grades),
                "pass_rate": round(pass_rate, 3),
                "gaps": sorted(required - taught),
            }
        )
    rows.sort(key=lambda row: row["coverage"])
    return rows


# --------------------------------------------------------------------------
# Equity and rollups
# --------------------------------------------------------------------------

def equity_gaps(district: District, subject: str) -> Dict[str, Any]:
    """
    Proficiency for each subgroup vs the district overall.

    A positive gap means the subgroup trails the district. Anything
    over 10 points is flagged for the equity office.
    """
    students = list(district.students.values())
    overall = proficiency_rate(students, subject)
    subgroup_rows: Dict[str, Any] = {}
    for subgroup in SUBGROUPS:
        members = [s for s in students if subgroup in s.subgroups()]
        if not members:
            continue
        rate = proficiency_rate(members, subject)
        gap_points = round((overall - rate) * 100, 1)
        subgroup_rows[subgroup] = {
            "students": len(members),
            "proficiency": round(rate, 3),
            "gap_points": gap_points,
            "flagged": gap_points > 10.0,
        }
    return {
        "subject": subject,
        "overall_proficiency": round(overall, 3),
        "subgroups": subgroup_rows,
    }


def school_report(district: District, school_name: str) -> Dict[str, Any]:
    """Report card for one building."""
    school = district.school_by_name(school_name)
    students = district.students_at(school.school_id)
    if not students:
        raise MetricsError(f"{school.name} has no enrolled students")
    report: Dict[str, Any] = {
        "school": school.name,
        "level": school.level,
        "enrollment": len(students),
        "capacity": school.enrollment_capacity,
        "attendance_rate": round(attendance_rate(students), 3),
        "chronic_absentee_rate": round(chronic_absentee_rate(students), 3),
        "average_gpa": round(mean(s.gpa for s in students), 2),
        "proficiency": {},
        "teachers": len(district.teachers_at(school.school_id)),
    }
    for subject in SUBJECTS:
        report["proficiency"][subject] = round(proficiency_rate(students, subject), 3)
    return report


def student_growth_percentiles(district: District, subject: str, bands: int = 5) -> Dict[str, float]:
    """
    Peer-banded Student Growth Percentiles (SGP).

    `growth_percentiles` ranks raw deltas district-wide, which rewards
    students who started low (more room to grow). Maryland's SGP model
    instead compares each student only to peers with a similar starting
    score. Here students are split into `bands` groups by pre-score and
    ranked within their band. A student alone in a band gets 50.0 (no
    peers means no evidence either way).
    """
    if subject not in SUBJECTS:
        raise MetricsError(f"unknown subject {subject!r}")
    if bands < 1:
        raise MetricsError(f"bands must be >= 1, got {bands}")
    scored = [
        (student.student_id, student.assessments[subject])
        for student in district.students.values()
        if subject in student.assessments
    ]
    if not scored:
        raise MetricsError(f"no assessment results for {subject}")
    scored.sort(key=lambda pair: (pair[1].pre_score, pair[0]))

    percentiles: Dict[str, float] = {}
    band_size = max(1, len(scored) // bands)
    for start in range(0, len(scored), band_size):
        band = scored[start : start + band_size]
        if len(band) == 1:
            percentiles[band[0][0]] = 50.0
            continue
        ranked = sorted(band, key=lambda pair: (pair[1].growth, pair[0]))
        last = len(ranked) - 1
        for position, (student_id, _result) in enumerate(ranked):
            percentiles[student_id] = round(100.0 * position / last, 1)
    return percentiles


ATTENDANCE_TIERS = (
    ("Satisfactory", 0.95),  # >= 95% of days
    ("At Risk", CHRONIC_ABSENCE_THRESHOLD),  # 90 - 95%
    ("Chronic", 0.80),  # 80 - 90%
    ("Severe", 0.0),  # < 80%
)


def attendance_tiers(students: Iterable[Student]) -> Dict[str, int]:
    """
    Count students in each attendance tier.

    The binary chronic flag hides how far gone a student is; tiers let
    a school target outreach (At Risk gets a letter, Severe gets a
    home visit).
    """
    students = list(students)
    if not students:
        raise MetricsError("attendance_tiers needs at least one student")
    counts = {name: 0 for name, _floor in ATTENDANCE_TIERS}
    for student in students:
        for name, floor in ATTENDANCE_TIERS:
            if student.attendance_rate >= floor:
                counts[name] += 1
                break
    return counts


# Maryland report-card star bands: earned-points percentage thresholds.
STAR_THRESHOLDS = ((75.0, 5), (60.0, 4), (45.0, 3), (30.0, 2), (0.0, 1))

STAR_WEIGHTS = {
    "achievement": 0.40,  # mean MCAP proficiency across subjects
    "growth": 0.30,       # mean peer-banded SGP
    "attendance": 0.20,   # 1 - chronic absenteeism
    "on_track": 0.10,     # mean GPA / 4.0
}


def school_star_rating(district: District, school_name: str) -> Dict[str, Any]:
    """
    1-5 star rating per school, modeled on the MSDE report card.

    Each component is normalized to 0-1, weighted, and the earned
    percentage is mapped to stars with Maryland's published cut
    points (75 / 60 / 45 / 30).
    """
    school = district.school_by_name(school_name)
    students = district.students_at(school.school_id)
    if not students:
        raise MetricsError(f"{school.name} has no enrolled students")

    achievement = mean(proficiency_rate(students, subject) for subject in SUBJECTS)

    sgp_values: List[float] = []
    for subject in SUBJECTS:
        percentiles = student_growth_percentiles(district, subject)
        sgp_values.extend(
            percentiles[s.student_id] for s in students if s.student_id in percentiles
        )
    growth = (mean(sgp_values) / 100.0) if sgp_values else 0.0

    attendance_component = 1.0 - chronic_absentee_rate(students)
    on_track = mean(s.gpa for s in students) / 4.0

    components = {
        "achievement": round(achievement, 3),
        "growth": round(growth, 3),
        "attendance": round(attendance_component, 3),
        "on_track": round(on_track, 3),
    }
    # Rate from the rounded value so the reported percent and the star
    # count can never disagree at a cut point (59.96% must not print as
    # "60.0% but 3 stars").
    earned = round(
        100.0 * sum(STAR_WEIGHTS[name] * value for name, value in components.items()),
        1,
    )
    stars = next(star for floor, star in STAR_THRESHOLDS if earned >= floor)
    return {
        "school": school.name,
        "level": school.level,
        "components": components,
        "earned_percent": earned,
        "stars": stars,
    }


def star_ratings(district: District) -> List[Dict[str, Any]]:
    """Star ratings for every school, highest earned percentage first."""
    rows = [
        school_star_rating(district, school.name)
        for school in district.schools.values()
    ]
    rows.sort(key=lambda row: row["earned_percent"], reverse=True)
    return rows


def staff_summary(district: District) -> List[Dict[str, Any]]:
    """
    Per-school teacher rollup for the HR / certification office.

    Aggregates the effectiveness composites plus certification and
    experience so principals can compare staffing health at a glance.
    """
    rows: List[Dict[str, Any]] = []
    for school in sorted(district.schools.values(), key=lambda s: s.name):
        teachers = district.teachers_at(school.school_id)
        if not teachers:
            continue
        reports = [teacher_effectiveness(district, t.teacher_id) for t in teachers]
        highly = sum(1 for r in reports if r["rating"] == "Highly Effective")
        effective = sum(1 for r in reports if r["rating"] == "Effective")
        rows.append(
            {
                "school": school.name,
                "teachers": len(teachers),
                "certified_rate": round(
                    sum(1 for t in teachers if t.certified) / len(teachers), 3
                ),
                "avg_years_experience": round(
                    mean(t.years_experience for t in teachers), 1
                ),
                "avg_composite": round(mean(r["composite"] for r in reports), 3),
                "highly_effective": highly,
                "effective": effective,
                "developing_or_below": len(reports) - highly - effective,
                "avg_pd_hours": round(mean(t.pd_hours for t in teachers), 1),
            }
        )
    if not rows:
        raise MetricsError("district has no staffed schools")
    return rows


def data_quality_report(district: District) -> Dict[str, Any]:
    """
    Pre-report sanity audit.

    Referential integrity is enforced by District.validate(); this
    catches the *soft* problems a clean export can still contain:
    missing test results, empty sections, idle teachers, and buildings
    over capacity.
    """
    students = list(district.students.values())
    missing_assessments = {
        subject: sum(1 for s in students if subject not in s.assessments)
        for subject in SUBJECTS
    }
    enrolled_students = {e.student_id for e in district.enrollments}
    unscheduled_students = sorted(
        sid for sid in district.students if sid not in enrolled_students
    )
    used_sections = {e.section_id for e in district.enrollments}
    empty_sections = sorted(
        sid for sid in district.sections if sid not in used_sections
    )
    scheduled_teachers = {sec.teacher_id for sec in district.sections.values()}
    idle_teachers = sorted(
        tid for tid in district.teachers if tid not in scheduled_teachers
    )
    over_capacity = [
        school.name
        for school in district.schools.values()
        if len(district.students_at(school.school_id)) > school.enrollment_capacity
    ]
    issues = (
        sum(missing_assessments.values())
        + len(unscheduled_students)
        + len(empty_sections)
        + len(idle_teachers)
        + len(over_capacity)
    )
    return {
        "records": {
            "students": len(students),
            "teachers": len(district.teachers),
            "sections": len(district.sections),
            "enrollments": len(district.enrollments),
        },
        "missing_assessments": missing_assessments,
        "students_with_no_schedule": unscheduled_students,
        "sections_with_no_students": empty_sections,
        "teachers_with_no_sections": idle_teachers,
        "schools_over_capacity": over_capacity,
        "total_issues": issues,
        "clean": issues == 0,
    }


def district_summary(district: District) -> Dict[str, Any]:
    """District-wide rollup across all three pillars."""
    students = list(district.students.values())
    if not students:
        raise MetricsError("district has no students")
    teachers = list(district.teachers.values())
    summary: Dict[str, Any] = {
        "district": district.name,
        "schools": len(district.schools),
        "students": len(students),
        "teachers": len(teachers),
        "attendance_rate": round(attendance_rate(students), 3),
        "chronic_absentee_rate": round(chronic_absentee_rate(students), 3),
        "average_gpa": round(mean(s.gpa for s in students), 2),
        "certified_teacher_rate": round(
            sum(1 for t in teachers if t.certified) / len(teachers), 3
        ),
        "proficiency": {
            subject: round(proficiency_rate(students, subject), 3) for subject in SUBJECTS
        },
        "schools_detail": [
            school_report(district, school.name)
            for school in sorted(district.schools.values(), key=lambda s: s.name)
        ],
    }
    return summary
