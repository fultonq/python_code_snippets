#include "train/infra/three_year_seeder.hpp"

#include "train/infra/date_format.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace train::infra {
namespace {

using domain::Days;

Days ymd(int y, unsigned m, unsigned d) {
  return std::chrono::year{y} / std::chrono::month{m} / std::chrono::day{d};
}

template <typename T>
T require(std::expected<T, domain::Error> result) {
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

struct SeedLocation {
  const char* name;
  const char* line1;
  const char* line2;
  const char* city;    // "City, ST"
  const char* postal;  // ZIP
};

// 12 venues across NJ, MD, MA, NY, PA, VA, NC, GA, FL, CT, DC (NY twice).
const std::array<SeedLocation, 12> kLocations = {{
    {"Princeton Training Center", "101 College Road West", "Suite 200",
     "Princeton, NJ", "08540"},
    {"Baltimore Harbor Learning Hub", "401 E Pratt Street", "Floor 8",
     "Baltimore, MD", "21202"},
    {"Boston Seaport Academy", "50 Northern Avenue", "", "Boston, MA",
     "02210"},
    {"Manhattan Midtown Institute", "350 Fifth Avenue", "Suite 4200",
     "New York, NY", "10118"},
    {"Philadelphia Market Hall", "30 S 15th Street", "", "Philadelphia, PA",
     "19102"},
    {"Tysons Corner Skills Studio", "7900 Tysons One Place", "Suite 1100",
     "McLean, VA", "22102"},
    {"Research Triangle Campus", "800 Park Offices Drive", "", "Durham, NC",
     "27709"},
    {"Atlanta Midtown Labs", "1180 Peachtree Street NE", "Floor 12",
     "Atlanta, GA", "30309"},
    {"Tampa Bay Certification Center", "401 E Jackson Street", "Suite 2400",
     "Tampa, FL", "33602"},
    {"Hartford Capitol Annex", "185 Asylum Street", "", "Hartford, CT",
     "06103"},
    {"Washington DC Metro Academy", "1101 K Street NW", "Suite 700",
     "Washington, DC", "20005"},
    {"Brooklyn Tech Pavilion", "25 Kent Avenue", "Building A",
     "Brooklyn, NY", "11249"},
}};

const std::array<const char*, 24> kCourseTitles = {
    "An introduction to GRIDPLUS",
    "GRIDPLUS Advanced Layouts",
    "Tcl/Tk Professional Desktop Apps",
    "Modern C++17 Fundamentals",
    "C++20 Ranges and Chrono",
    "C++23 Library Essentials",
    "SQLite for Embedded Systems",
    "SOLID Architecture Workshop",
    "Domain-Driven Design in C++",
    "Secure Coding for Trainers",
    "Instructor Facilitation Skills",
    "Assessment and Certification Design",
    "Cloud Ops for Training Platforms",
    "REST APIs with Modern C++",
    "Testing Strategies with Catch2",
    "CI/CD for Desktop Toolchains",
    "Accessibility in Desktop UIs",
    "Performance Tuning Workshops",
    "Professional Presentation Skills",
    "Mentoring and Coaching Practitioners",
    "Curriculum Design Studio",
    "Enrollment Systems Operations",
    "Data Privacy for Learning Records",
    "Capstone: Training Platform Delivery",
};

const std::array<const char*, 8> kFormats = {
    "Presentation", "Workshop",   "Lab",         "Hybrid",
    "Seminar",      "Bootcamp",   "Masterclass", "Clinic",
};

const std::array<const char*, 40> kFirstNames = {
    "Avery", "Blake",  "Cameron", "Dana",   "Ellis",  "Finley", "Gray",
    "Harper", "Indigo", "Jordan",  "Kai",    "Logan",  "Morgan", "Noel",
    "Oakley", "Parker", "Quinn",   "Reese",  "Sage",   "Taylor", "Uma",
    "Val",    "Whitney","Xander",  "Yael",   "Zion",   "Alex",   "Blair",
    "Casey",  "Drew",   "Emery",   "Frankie","Glen",   "Hayden", "Ivan",
    "Jules",  "Kelly",  "Lee",     "Micah",  "Nico",
};

const std::array<const char*, 40> kLastNames = {
    "Nguyen",  "Patel",   "Garcia",  "Singh",   "Kim",     "Brown",
    "Martinez","Chen",    "Wilson",  "Anderson","Thomas",  "Jackson",
    "White",   "Harris",  "Clark",   "Lewis",   "Robinson","Walker",
    "Young",   "Allen",   "King",    "Wright",  "Scott",   "Torres",
    "Nguyen",  "Hill",    "Flores",  "Green",   "Adams",   "Nelson",
    "Baker",   "Hall",    "Rivera",  "Campbell","Mitchell","Carter",
    "Roberts", "Gomez",   "Phillips","Evans",
};

const std::array<const char*, 10> kTitles = {
    "Lead Instructor",        "Senior Trainer",
    "Principal Consultant",   "Curriculum Architect",
    "Certification Examiner", "Technical Coach",
    "Practice Lead",          "Visiting Fellow",
    "Lab Director",           "Program Mentor",
};

const std::array<const char*, 3> kRoles = {"lead", "co-instructor", "examiner"};
const std::array<const char*, 3> kAttend = {"present", "absent", "excused"};
const std::array<const char*, 3> kPayMethod = {"card", "invoice", "voucher"};
const std::array<const char*, 3> kPayStatus = {"settled", "pending", "refunded"};

domain::InventoryCounts snapshot(ports::ILocationRepository& locations,
                                 ports::IInstructorRepository& instructors,
                                 ports::ICourseRepository& courses,
                                 ports::IOfferingRepository& offerings,
                                 ports::IStudentRepository& students,
                                 ports::IEnrollmentRepository& enrollments,
                                 ports::IEnrollmentOutcomesRepository& outcomes) {
  domain::InventoryCounts c;
  c.locations = locations.count();
  c.instructors = instructors.count();
  c.courses = courses.course_count();
  c.course_modules = courses.module_count();
  c.course_offerings = offerings.count();
  c.teaching_assignments = instructors.assignment_count();
  c.students = students.count();
  c.enrollments = enrollments.count();
  c.certificates = outcomes.certificate_count();
  c.attendance = outcomes.attendance_count();
  c.assessment_results = outcomes.assessment_count();
  c.payments = outcomes.payment_count();
  return c;
}

}  // namespace

std::expected<domain::InventoryCounts, domain::Error>
ThreeYearCatalogSeeder::seed() {
  try {
    if (courses_.course_count() > 0) {
      return snapshot(locations_, instructors_, courses_, offerings_, students_,
                      enrollments_, outcomes_);
    }

    uow_.begin();
    std::mt19937 rng(rng_seed_);
    std::uniform_int_distribution<int> loc_pick(0, targets_.locations - 1);
    std::uniform_int_distribution<int> seat_dist(2, 8);
    std::uniform_int_distribution<int> price_jitter(-15000, 25000);

    std::vector<domain::Location> location_rows;
    location_rows.reserve(targets_.locations);
    for (int i = 0; i < targets_.locations; ++i) {
      const auto& seed = kLocations[static_cast<std::size_t>(i)];
      domain::Location loc;
      loc.name = seed.name;
      loc.line1 = seed.line1;
      loc.line2 = seed.line2;
      loc.city = seed.city;
      loc.postal = seed.postal;
      location_rows.push_back(require(locations_.insert(loc)));
    }

    std::vector<domain::Instructor> instructor_rows;
    instructor_rows.reserve(targets_.instructors);
    for (int i = 0; i < targets_.instructors; ++i) {
      domain::Instructor inst;
      inst.name = std::string(kFirstNames[i % 40]) + " " +
                  kLastNames[(i * 3) % 40];
      inst.title = kTitles[i % 10];
      inst.credentials = (i % 3 == 0)   ? "MSc, CPTD"
                         : (i % 3 == 1) ? "BSc, CompTIA CTT+"
                                       : "PhD, PMP";
      inst.bio = inst.name + " delivers professional training with a focus on " +
                 std::string(kCourseTitles[i % 24]) +
                 " and certification readiness.";
      inst.specialties =
          std::string(kFormats[i % 8]) + ", Assessment, Mentoring";
      inst.active = (i % 11) != 0;
      instructor_rows.push_back(require(instructors_.insert(inst)));
    }

    std::vector<domain::Course> course_rows;
    course_rows.reserve(targets_.courses);
    const int modules_per_course =
        targets_.course_modules / targets_.courses;  // 4
    for (int i = 0; i < targets_.courses; ++i) {
      domain::Course course;
      char code[8];
      std::snprintf(code, sizeof(code), "TR%02d", i + 1);
      course.code = code;
      course.title = kCourseTitles[static_cast<std::size_t>(i)];
      course.description =
          "Professional certification pathway covering " + course.title +
          ". Includes guided labs, assessments, and instructor coaching.";
      course.format = kFormats[static_cast<std::size_t>(i % kFormats.size())];
      course.duration_hours = 8 + (i % 5) * 8;
      course.price = domain::Money{45000 + i * 2500, "USD"};
      course.prerequisites =
          (i == 0) ? "None"
                   : "Completion of prior pathway module or equivalent.";
      course.objectives =
          "Apply " + course.title +
          " techniques in production training environments.";
      course.max_students = 12 + (i % 5) * 2;
      course = require(courses_.insert(course));
      course_rows.push_back(course);

      for (int m = 0; m < modules_per_course; ++m) {
        domain::CourseModule mod;
        mod.course_id = course.id;
        char mcode[16];
        std::snprintf(mcode, sizeof(mcode), "%s-M%d", course.code.c_str(),
                      m + 1);
        mod.code = mcode;
        mod.title = "Module " + std::to_string(m + 1) + ": " + course.title;
        mod.summary =
            "Topics covered include theory, guided practice, and assessment "
            "checkpoints for " +
            course.title + ".";
        mod.sequence = m + 1;
        mod.hours = std::max(2, course.duration_hours / modules_per_course);
        require(courses_.insert_module(mod));
      }
    }

    // 3 years × 2 starts/year × 24 courses = 144 offerings.
    const std::array<int, 3> years = {2024, 2025, 2026};
    const std::array<unsigned, 2> start_months = {3, 9};
    std::vector<domain::CourseOffering> offering_rows;
    offering_rows.reserve(targets_.course_offerings);

    for (const auto& course : course_rows) {
      for (int y : years) {
        for (unsigned month : start_months) {
          domain::CourseOffering off;
          off.course_id = course.id;
          off.location_id =
              location_rows[static_cast<std::size_t>(loc_pick(rng))].id;
          const int day = 5 + static_cast<int>(rng() % 10);
          off.start = ymd(y, month, static_cast<unsigned>(day));
          off.end = off.start + std::chrono::days{
                                    std::max(1, course.duration_hours / 8)};
          off.enroll_open = off.start - std::chrono::days{60};
          off.enroll_close = off.start - std::chrono::days{7};
          if ((rng() % 5) == 0) {
            off.price_override = domain::Money{
                course.price.cents + price_jitter(rng), "USD"};
          }
          off.seats_remaining = seat_dist(rng);
          offering_rows.push_back(require(offerings_.insert(off)));
        }
      }
    }

    // Exactly targets_.teaching_assignments rows (lead on every offering,
    // then co-instructors until the target is met).
    int assignments = 0;
    for (std::size_t oi = 0; oi < offering_rows.size(); ++oi) {
      domain::TeachingAssignment ta;
      ta.course_offering_id = offering_rows[oi].id;
      ta.instructor_id =
          instructor_rows[oi % instructor_rows.size()].id;
      ta.role = "lead";
      require(instructors_.assign(ta));
      ++assignments;
    }
    for (std::size_t oi = 0;
         assignments < targets_.teaching_assignments &&
         oi < offering_rows.size();
         ++oi) {
      domain::TeachingAssignment ta;
      ta.course_offering_id = offering_rows[oi].id;
      ta.instructor_id =
          instructor_rows[(oi + 17) % instructor_rows.size()].id;
      if (ta.instructor_id ==
          instructor_rows[oi % instructor_rows.size()].id) {
        ta.instructor_id =
            instructor_rows[(oi + 1) % instructor_rows.size()].id;
      }
      ta.role = "co-instructor";
      require(instructors_.assign(ta));
      ++assignments;
    }
    if (assignments != targets_.teaching_assignments) {
      uow_.rollback();
      return std::unexpected(domain::Error::validation(
          "teaching_assignment count mismatch"));
    }

    const int active_n = 150;
    const Days epoch = ymd(2024, 1, 1);
    const Days horizon = ymd(2026, 12, 29);
    std::vector<domain::Student> student_rows;
    student_rows.reserve(targets_.students);
    for (int i = 0; i < targets_.students; ++i) {
      domain::Student s;
      char ext[16];
      std::snprintf(ext, sizeof(ext), "STU-%04d", i + 1);
      s.external_id = ext;
      s.name = std::string(kFirstNames[i % 40]) + " " +
               kLastNames[(i * 5 + 11) % 40];
      s.email = std::string(kFirstNames[i % 40]) + "." +
                kLastNames[(i * 5 + 11) % 40] + std::to_string(i + 1) +
                "@learners.example";
      s.enrolled_since =
          epoch + std::chrono::days{static_cast<int>(rng() % 1000)};
      if (s.enrolled_since > horizon) {
        s.enrolled_since = horizon - std::chrono::days{30};
      }
      if (i < active_n) {
        s.status = domain::StudentStatus::Active;
      } else {
        s.status = domain::StudentStatus::Former;
        s.departed_on =
            s.enrolled_since +
            std::chrono::days{90 + static_cast<int>(rng() % 400)};
        if (*s.departed_on > horizon) s.departed_on = horizon;
      }
      student_rows.push_back(require(students_.insert(s)));
    }

    std::uniform_int_distribution<std::size_t> student_pick(
        0, student_rows.size() - 1);
    std::uniform_int_distribution<std::size_t> offering_pick(
        0, offering_rows.size() - 1);
    std::unordered_set<std::uint64_t> seen;
    seen.reserve(static_cast<std::size_t>(targets_.enrollments) * 2);
    std::unordered_map<std::int64_t, domain::CourseOffering> offerings_by_id;
    offerings_by_id.reserve(offering_rows.size());
    for (const auto& off : offering_rows) {
      offerings_by_id.emplace(off.id, off);
    }

    std::vector<domain::Enrollment> enrollment_rows;
    enrollment_rows.reserve(targets_.enrollments);

    int inserted = 0;
    int attempts = 0;
    while (inserted < targets_.enrollments &&
           attempts < targets_.enrollments * 30) {
      ++attempts;
      const auto& student = student_rows[student_pick(rng)];
      const auto& offering = offering_rows[offering_pick(rng)];
      const std::uint64_t key =
          (static_cast<std::uint64_t>(student.id) << 32) |
          static_cast<std::uint64_t>(offering.id);
      if (!seen.insert(key).second) continue;

      domain::Enrollment e;
      e.student_id = student.id;
      e.course_offering_id = offering.id;
      e.booked_on = offering.enroll_open +
                    std::chrono::days{static_cast<int>(rng() % 40)};
      if (e.booked_on > offering.enroll_close) e.booked_on = offering.enroll_close;
      const int roll = static_cast<int>(rng() % 100);
      if (roll < 40) e.status = domain::EnrollmentStatus::Certified;
      else if (roll < 65) e.status = domain::EnrollmentStatus::Completed;
      else if (roll < 85) e.status = domain::EnrollmentStatus::Booked;
      else e.status = domain::EnrollmentStatus::Withdrawn;
      enrollment_rows.push_back(require(enrollments_.insert(e)));
      ++inserted;
    }
    if (inserted != targets_.enrollments) {
      uow_.rollback();
      return std::unexpected(
          domain::Error::validation("enrollment count mismatch"));
    }

    auto offering_for = [&](const domain::Enrollment& e)
        -> const domain::CourseOffering& {
      return offerings_by_id.at(e.course_offering_id);
    };

    // Certificates issued on/after the linked offering's end date.
    int certs = 0;
    for (const auto& e : enrollment_rows) {
      if (certs >= targets_.certificates) break;
      if (e.status != domain::EnrollmentStatus::Certified &&
          e.status != domain::EnrollmentStatus::Completed) {
        continue;
      }
      const auto& off = offering_for(e);
      domain::Certificate c;
      c.enrollment_id = e.id;
      char num[24];
      std::snprintf(num, sizeof(num), "CERT-2026-%05d", certs + 1);
      c.certificate_number = num;
      c.issued_on = off.end + std::chrono::days{1};
      c.credential_name = "Professional Training Certificate";
      require(outcomes_.insert_certificate(c));
      ++certs;
    }
    for (std::size_t i = 0;
         certs < targets_.certificates && i < enrollment_rows.size(); ++i) {
      if (enrollment_rows[i].status == domain::EnrollmentStatus::Certified ||
          enrollment_rows[i].status == domain::EnrollmentStatus::Completed) {
        continue;
      }
      const auto& off = offering_for(enrollment_rows[i]);
      domain::Certificate c;
      c.enrollment_id = enrollment_rows[i].id;
      char num[24];
      std::snprintf(num, sizeof(num), "CERT-2026-%05d", certs + 1);
      c.certificate_number = num;
      c.issued_on = off.end + std::chrono::days{1};
      c.credential_name = "Professional Training Certificate";
      require(outcomes_.insert_certificate(c));
      ++certs;
    }

    // Attendance sessions fall on the offering calendar span.
    int att = 0;
    while (att < targets_.attendance) {
      const auto& e =
          enrollment_rows[static_cast<std::size_t>(att) % enrollment_rows.size()];
      const auto& off = offering_for(e);
      const auto span_days =
          std::max(1, static_cast<int>((off.end - off.start).count()));
      domain::Attendance a;
      a.enrollment_id = e.id;
      a.session_date = off.start + std::chrono::days{att % span_days};
      a.status = kAttend[att % kAttend.size()];
      require(outcomes_.insert_attendance(a));
      ++att;
    }

    // Assessments recorded during the offering window.
    int assessments = 0;
    while (assessments < targets_.assessment_results) {
      const auto& e = enrollment_rows[static_cast<std::size_t>(assessments) %
                                      enrollment_rows.size()];
      const auto& off = offering_for(e);
      const auto span_days =
          std::max(1, static_cast<int>((off.end - off.start).count()));
      domain::AssessmentResult r;
      r.enrollment_id = e.id;
      const bool capstone = assessments % 2 != 0;
      r.assessment_name = capstone ? "Capstone Practical" : "Module Quiz";
      r.max_score = 100.0;
      r.score = 55.0 + static_cast<double>(rng() % 46);
      r.recorded_on =
          capstone ? off.end
                   : off.start + std::chrono::days{(assessments % span_days)};
      require(outcomes_.insert_assessment(r));
      ++assessments;
    }

    int pays = 0;
    while (pays < targets_.payments) {
      const auto& e =
          enrollment_rows[static_cast<std::size_t>(pays) % enrollment_rows.size()];
      domain::Payment p;
      p.enrollment_id = e.id;
      p.amount = domain::Money{35000 + (pays % 20) * 1500, "USD"};
      p.paid_on = e.booked_on;
      p.method = kPayMethod[pays % kPayMethod.size()];
      p.status = kPayStatus[pays % kPayStatus.size()];
      require(outcomes_.insert_payment(p));
      ++pays;
    }

    auto counts = snapshot(locations_, instructors_, courses_, offerings_,
                           students_, enrollments_, outcomes_);
    if (counts.primary_total() != 1669 ||
        counts.teaching_assignments != targets_.teaching_assignments ||
        counts.certificates != targets_.certificates ||
        counts.attendance != targets_.attendance ||
        counts.assessment_results != targets_.assessment_results ||
        counts.payments != targets_.payments) {
      uow_.rollback();
      return std::unexpected(domain::Error::validation(
          "seed inventory mismatch before commit (primary_total=" +
          std::to_string(counts.primary_total()) + ")"));
    }

    uow_.commit();
    return counts;
  } catch (const std::exception& ex) {
    try {
      uow_.rollback();
    } catch (...) {
    }
    return std::unexpected(domain::Error::persistence(ex.what()));
  }
}

}  // namespace train::infra
