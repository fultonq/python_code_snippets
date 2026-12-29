#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace train::domain {

using Days = std::chrono::sys_days;

struct Money {
  std::int64_t cents{};
  std::string currency{"USD"};
};

enum class StudentStatus { Active, Former };
enum class EnrollmentStatus { Booked, Completed, Withdrawn, Certified };

inline const char* to_string(StudentStatus s) {
  return s == StudentStatus::Active ? "active" : "former";
}

inline const char* to_string(EnrollmentStatus s) {
  switch (s) {
    case EnrollmentStatus::Booked:
      return "booked";
    case EnrollmentStatus::Completed:
      return "completed";
    case EnrollmentStatus::Withdrawn:
      return "withdrawn";
    case EnrollmentStatus::Certified:
      return "certified";
  }
  return "booked";
}

inline StudentStatus student_status_from(std::string_view v) {
  return v == "former" ? StudentStatus::Former : StudentStatus::Active;
}

inline EnrollmentStatus enrollment_status_from(std::string_view v) {
  if (v == "completed") return EnrollmentStatus::Completed;
  if (v == "withdrawn") return EnrollmentStatus::Withdrawn;
  if (v == "certified") return EnrollmentStatus::Certified;
  return EnrollmentStatus::Booked;
}

struct Location {
  std::int64_t id{};
  std::string name;
  std::string line1;
  std::string line2;
  std::string city;
  std::string postal;
};

struct Instructor {
  std::int64_t id{};
  std::string name;
  std::string title;
  std::string credentials;
  std::string bio;
  std::string specialties;
  bool active{true};
};

struct CourseModule {
  std::int64_t id{};
  std::int64_t course_id{};
  std::string code;
  std::string title;
  std::string summary;
  int sequence{};
  int hours{};
};

struct Course {
  std::int64_t id{};
  std::string code;
  std::string title;
  std::string description;
  std::string format;
  int duration_hours{};
  Money price{};
  std::string prerequisites;
  std::string objectives;
  int max_students{16};
};

struct CourseOffering {
  std::int64_t id{};
  std::int64_t course_id{};
  std::int64_t location_id{};
  Days start{};
  Days end{};
  Days enroll_open{};
  Days enroll_close{};
  std::optional<Money> price_override;
  int seats_remaining{};
};

struct TeachingAssignment {
  std::int64_t id{};
  std::int64_t course_offering_id{};
  std::int64_t instructor_id{};
  std::string role{"lead"};  // lead | co-instructor | examiner
};

struct Student {
  std::int64_t id{};
  std::string external_id;
  std::string name;
  std::string email;
  StudentStatus status{StudentStatus::Active};
  Days enrolled_since{};
  std::optional<Days> departed_on;
};

struct Enrollment {
  std::int64_t id{};
  std::int64_t student_id{};
  std::int64_t course_offering_id{};
  Days booked_on{};
  EnrollmentStatus status{EnrollmentStatus::Booked};
};

struct Certificate {
  std::int64_t id{};
  std::int64_t enrollment_id{};
  std::string certificate_number;
  Days issued_on{};
  std::string credential_name;
};

struct Attendance {
  std::int64_t id{};
  std::int64_t enrollment_id{};
  Days session_date{};
  std::string status;  // present | absent | excused
};

struct AssessmentResult {
  std::int64_t id{};
  std::int64_t enrollment_id{};
  std::string assessment_name;
  double score{};
  double max_score{100.0};
  Days recorded_on{};
};

struct Payment {
  std::int64_t id{};
  std::int64_t enrollment_id{};
  Money amount{};
  Days paid_on{};
  std::string method;  // card | invoice | voucher
  std::string status;  // settled | pending | refunded
};

/// All 12 ERD entity row counts. Primary total must be 1669.
struct InventoryCounts {
  int locations{};
  int instructors{};
  int courses{};
  int course_modules{};
  int course_offerings{};
  int teaching_assignments{};
  int students{};
  int enrollments{};
  int certificates{};
  int attendance{};
  int assessment_results{};
  int payments{};

  [[nodiscard]] constexpr int primary_total() const {
    return locations + instructors + courses + course_modules +
           course_offerings + teaching_assignments + students + enrollments +
           certificates + attendance + assessment_results + payments;
  }
};

/// 3-year professional catalog (2024–2026) totaling 1669 ERD rows.
inline constexpr InventoryCounts kThreeYearTargets{
    /*locations=*/12,
    /*instructors=*/40,
    /*courses=*/24,
    /*course_modules=*/96,
    /*course_offerings=*/144,       // 24 × 3 years × 2 starts
    /*teaching_assignments=*/180,
    /*students=*/250,               // 150 active + 100 former
    /*enrollments=*/320,
    /*certificates=*/120,
    /*attendance=*/200,
    /*assessment_results=*/163,
    /*payments=*/120,
};

static_assert(kThreeYearTargets.primary_total() == 1669,
              "ERD inventory must total 1669 records");

}  // namespace train::domain
