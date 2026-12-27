#!/usr/bin/env python3
"""Tests for refined metrics: SGP, attendance tiers, stars, staff, quality."""

import io
import unittest
from contextlib import redirect_stdout

from edumetrics.cli import main
from edumetrics.data import build_ccps_district
from edumetrics.metrics import (
    MetricsError,
    attendance_tiers,
    data_quality_report,
    school_star_rating,
    staff_summary,
    star_ratings,
    student_growth_percentiles,
)
from edumetrics.models import (
    AssessmentResult,
    Course,
    District,
    Enrollment,
    School,
    Section,
    Student,
    Teacher,
    Unit,
)


def _student(sid, present, pre, post, level, gpa=3.0, school="HS-X"):
    student = Student(
        student_id=sid,
        name=sid,
        school_id=school,
        grade_level=9,
        days_enrolled=180,
        days_present=present,
        gpa=gpa,
    )
    student.assessments["ELA"] = AssessmentResult("ELA", pre, post, level)
    return student


def _full_student(sid, present, pre, post, level, gpa=3.0):
    """A student assessed in all three subjects (for whole-district paths)."""
    student = _student(sid, present, pre, post, level, gpa)
    student.assessments["Math"] = AssessmentResult("Math", pre, post, level)
    student.assessments["Science"] = AssessmentResult("Science", pre, post, level)
    return student


def _district_with(students):
    district = District(name="Fixture")
    district.add_school(School("HS-X", "Fixture High", "HS", 500))
    district.add_teacher(Teacher("T-1", "Ms. Rivers", "HS-X", "ELA", 8, True, 3.4, 30.0))
    unit = Unit("U1", "Unit 1", ("RL.1",), ("RL.1",), ("RL.1",), 20, 20)
    district.add_course(Course("C-ELA", "English", "ELA", 9, [unit]))
    district.add_section(Section("SEC-1", "C-ELA", "T-1", "HS-X"))
    for student in students:
        district.add_student(student)
        district.enroll(Enrollment(student.student_id, "SEC-1", 70.0))
    district.validate()
    return district


class SgpTests(unittest.TestCase):
    def test_peer_banding_separates_high_and_low_starters(self) -> None:
        """
        Four students, two pre-score bands (bands=2).

        Low band:  L1 pre=10 growth +5, L2 pre=12 growth +1
        High band: H1 pre=80 growth +3, H2 pre=82 growth +9
        Within-band ranking: L2=0, L1=100, H1=0, H2=100.
        District-wide ranking would have put H1 (+3) above L2 (+1);
        banding compares like with like instead.
        """
        district = _district_with(
            [
                _student("L1", 175, 10, 15, 2),
                _student("L2", 175, 12, 13, 2),
                _student("H1", 175, 80, 83, 4),
                _student("H2", 175, 82, 91, 4),
            ]
        )
        sgp = student_growth_percentiles(district, "ELA", bands=2)
        self.assertEqual(sgp["L2"], 0.0)
        self.assertEqual(sgp["L1"], 100.0)
        self.assertEqual(sgp["H1"], 0.0)
        self.assertEqual(sgp["H2"], 100.0)

    def test_singleton_band_gets_fifty(self) -> None:
        district = _district_with([_student("S-1", 175, 50, 60, 3)])
        sgp = student_growth_percentiles(district, "ELA", bands=5)
        self.assertEqual(sgp["S-1"], 50.0)

    def test_bad_inputs(self) -> None:
        district = _district_with([_student("S-1", 175, 50, 60, 3)])
        with self.assertRaises(MetricsError):
            student_growth_percentiles(district, "Art")
        with self.assertRaises(MetricsError):
            student_growth_percentiles(district, "ELA", bands=0)
        with self.assertRaises(MetricsError):
            student_growth_percentiles(district, "Math")


class AttendanceTierTests(unittest.TestCase):
    def test_tier_boundaries(self) -> None:
        """
        171/180 = 95.0% Satisfactory (boundary)
        170/180 = 94.4% At Risk
        162/180 = 90.0% At Risk (boundary)
        161/180 = 89.4% Chronic
        144/180 = 80.0% Chronic (boundary)
        143/180 = 79.4% Severe
        """
        students = [
            _student("A", 171, 50, 55, 3),
            _student("B", 170, 50, 55, 3),
            _student("C", 162, 50, 55, 3),
            _student("D", 161, 50, 55, 3),
            _student("E", 144, 50, 55, 3),
            _student("F", 143, 50, 55, 3),
        ]
        tiers = attendance_tiers(students)
        self.assertEqual(
            tiers,
            {"Satisfactory": 1, "At Risk": 2, "Chronic": 2, "Severe": 1},
        )

    def test_empty_raises(self) -> None:
        with self.assertRaises(MetricsError):
            attendance_tiers([])


class StarRatingTests(unittest.TestCase):
    def test_hand_computed_components(self) -> None:
        """
        One perfect-attendance student, proficient in all three subjects,
        GPA 4.0. Singleton SGP bands give growth 50, so:
        earned = 40*1.0 + 30*0.5 + 20*1.0 + 10*1.0 = 85.0 -> 5 stars.
        """
        student = _student("S-1", 180, 50, 60, 3, gpa=4.0)
        student.assessments["Math"] = AssessmentResult("Math", 50, 60, 3)
        student.assessments["Science"] = AssessmentResult("Science", 50, 60, 3)
        district = _district_with([student])
        row = school_star_rating(district, "Fixture High")
        self.assertEqual(row["components"]["achievement"], 1.0)
        self.assertEqual(row["components"]["growth"], 0.5)    # singleton bands
        self.assertEqual(row["components"]["attendance"], 1.0)
        self.assertEqual(row["components"]["on_track"], 1.0)
        # earned = 40*1 + 30*0.5 + 20*1 + 10*1 = 85.0 -> 5 stars
        self.assertEqual(row["earned_percent"], 85.0)
        self.assertEqual(row["stars"], 5)

    def test_star_cut_points(self) -> None:
        from edumetrics.metrics import STAR_THRESHOLDS

        def stars_for(earned):
            return next(star for floor, star in STAR_THRESHOLDS if earned >= floor)

        self.assertEqual(stars_for(75.0), 5)
        self.assertEqual(stars_for(74.9), 4)
        self.assertEqual(stars_for(60.0), 4)
        self.assertEqual(stars_for(45.0), 3)
        self.assertEqual(stars_for(30.0), 2)
        self.assertEqual(stars_for(29.9), 1)

    def test_all_schools_rated(self) -> None:
        district = build_ccps_district(students_per_school=12, teachers_per_school=3)
        rows = star_ratings(district)
        self.assertEqual(len(rows), 10)
        earned = [row["earned_percent"] for row in rows]
        self.assertEqual(earned, sorted(earned, reverse=True))
        for row in rows:
            self.assertIn(row["stars"], (1, 2, 3, 4, 5))


class StaffSummaryTests(unittest.TestCase):
    def test_rollup_counts(self) -> None:
        district = build_ccps_district(students_per_school=12, teachers_per_school=3)
        rows = staff_summary(district)
        self.assertEqual(len(rows), 10)
        for row in rows:
            self.assertEqual(row["teachers"], 3)
            self.assertEqual(
                row["highly_effective"] + row["effective"] + row["developing_or_below"],
                row["teachers"],
            )
            self.assertGreaterEqual(row["certified_rate"], 0.0)
            self.assertLessEqual(row["certified_rate"], 1.0)


class DataQualityTests(unittest.TestCase):
    def test_clean_generated_district(self) -> None:
        district = build_ccps_district(students_per_school=8, teachers_per_school=3)
        report = data_quality_report(district)
        self.assertTrue(report["clean"])
        self.assertEqual(report["total_issues"], 0)
        self.assertEqual(report["records"]["students"], 80)

    def test_detects_soft_issues(self) -> None:
        district = _district_with([_student("S-1", 175, 50, 60, 3)])
        # S-2 has no Math/Science anywhere and no schedule; T-2 has no sections.
        district.add_student(_student("S-2", 175, 40, 44, 2))
        district.students["S-2"].assessments.clear()
        district.add_teacher(Teacher("T-2", "Idle", "HS-X", "Math", 2, True, 3.0, 8.0))
        report = data_quality_report(district)
        self.assertFalse(report["clean"])
        self.assertEqual(report["students_with_no_schedule"], ["S-2"])
        self.assertEqual(report["teachers_with_no_sections"], ["T-2"])
        self.assertEqual(report["missing_assessments"]["ELA"], 1)
        self.assertEqual(report["missing_assessments"]["Math"], 2)


class RefinedCliTests(unittest.TestCase):
    """
    CLI commands run against an injected three-student fixture district,
    so these tests never build the full synthetic district.
    """

    def setUp(self) -> None:
        self.district = _district_with(
            [
                _full_student("S-1", 180, 60, 80, 4, gpa=3.8),
                _full_student("S-2", 150, 50, 55, 2, gpa=2.4),
                _full_student("S-3", 171, 40, 42, 3, gpa=3.0),
            ]
        )
        self.factory_seeds: list = []

    def _factory(self, seed: int):
        self.factory_seeds.append(seed)
        return self.district

    def _run(self, *argv):
        buffer = io.StringIO()
        with redirect_stdout(buffer):
            status = main(list(argv), district_factory=self._factory)
        return status, buffer.getvalue()

    def test_stars_command(self) -> None:
        status, output = self._run("stars")
        self.assertEqual(status, 0)
        self.assertIn("star rating", output)
        self.assertIn("★", output)
        self.assertIn("Fixture High", output)

    def test_staff_command(self) -> None:
        status, output = self._run("staff")
        self.assertEqual(status, 0)
        self.assertIn("Staffing health", output)
        self.assertIn("Fixture High", output)

    def test_quality_command(self) -> None:
        status, output = self._run("quality")
        self.assertEqual(status, 0)
        self.assertIn("verdict: CLEAN", output)

    def test_factory_receives_cli_seed(self) -> None:
        status, _output = self._run("--seed", "7", "district")
        self.assertEqual(status, 0)
        self.assertEqual(self.factory_seeds, [7])

    def test_default_factory_still_used_when_not_injected(self) -> None:
        buffer = io.StringIO()
        with redirect_stdout(buffer):
            status = main(["quality"])
        self.assertEqual(status, 0)
        self.assertIn("verdict: CLEAN", buffer.getvalue())


class ViewIntegrationTests(unittest.TestCase):
    def test_school_table_has_stars_column(self) -> None:
        from edumetrics.views import school_table

        district = build_ccps_district(students_per_school=10, teachers_per_school=3)
        columns, rows = school_table(district)
        self.assertIn("Stars", columns)
        star_index = columns.index("Stars")
        for row in rows:
            self.assertTrue(set(row[star_index]) <= {"★"})
            self.assertGreaterEqual(len(row[star_index]), 1)


if __name__ == "__main__":
    unittest.main()
