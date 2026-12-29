#pragma once

#include "train/infra/sqlite_connection.hpp"
#include "train/ports/i_course_repository.hpp"
#include "train/ports/i_enrollment_repository.hpp"
#include "train/ports/i_instructor_repository.hpp"
#include "train/ports/i_location_repository.hpp"
#include "train/ports/i_offering_repository.hpp"
#include "train/ports/i_student_repository.hpp"

namespace train::infra {

class SqliteLocationRepository final : public ports::ILocationRepository {
 public:
  explicit SqliteLocationRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<domain::Location, domain::Error> by_id(
      std::int64_t id) const override;
  std::expected<std::vector<domain::Location>, domain::Error> all()
      const override;
  std::expected<domain::Location, domain::Error> insert(
      const domain::Location& location) override;
  [[nodiscard]] int count() const override;

 private:
  SqliteConnection& db_;
};

class SqliteInstructorRepository final : public ports::IInstructorRepository {
 public:
  explicit SqliteInstructorRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<domain::Instructor, domain::Error> by_id(
      std::int64_t id) const override;
  std::expected<std::vector<domain::Instructor>, domain::Error> for_offering(
      std::int64_t offering_id) const override;
  std::expected<domain::Instructor, domain::Error> insert(
      const domain::Instructor& instructor) override;
  std::expected<domain::TeachingAssignment, domain::Error> assign(
      const domain::TeachingAssignment& assignment) override;
  [[nodiscard]] int count() const override;
  [[nodiscard]] int assignment_count() const override;

 private:
  SqliteConnection& db_;
};

class SqliteCourseRepository final : public ports::ICourseRepository {
 public:
  explicit SqliteCourseRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<std::vector<domain::Course>, domain::Error> all()
      const override;
  std::expected<domain::Course, domain::Error> by_id(
      std::int64_t id) const override;
  std::expected<domain::Course, domain::Error> by_code(
      const std::string& code) const override;
  std::expected<std::vector<domain::CourseModule>, domain::Error> modules_for(
      std::int64_t course_id) const override;
  std::expected<domain::Course, domain::Error> insert(
      const domain::Course& course) override;
  std::expected<domain::CourseModule, domain::Error> insert_module(
      const domain::CourseModule& module) override;
  [[nodiscard]] int course_count() const override;
  [[nodiscard]] int module_count() const override;

 private:
  SqliteConnection& db_;
};

class SqliteOfferingRepository final : public ports::IOfferingRepository {
 public:
  explicit SqliteOfferingRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<std::vector<domain::CourseOffering>, domain::Error> for_course(
      std::int64_t course_id) const override;
  std::expected<domain::CourseOffering, domain::Error> by_id(
      std::int64_t id) const override;
  std::expected<domain::CourseOffering, domain::Error> insert(
      const domain::CourseOffering& offering) override;
  [[nodiscard]] int count() const override;

 private:
  SqliteConnection& db_;
};

class SqliteStudentRepository final : public ports::IStudentRepository {
 public:
  explicit SqliteStudentRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<domain::Student, domain::Error> by_id(
      std::int64_t id) const override;
  std::expected<domain::Student, domain::Error> insert(
      const domain::Student& student) override;
  [[nodiscard]] int count() const override;
  [[nodiscard]] int count_by_status(
      domain::StudentStatus status) const override;

 private:
  SqliteConnection& db_;
};

class SqliteEnrollmentRepository final : public ports::IEnrollmentRepository {
 public:
  explicit SqliteEnrollmentRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<domain::Enrollment, domain::Error> insert(
      const domain::Enrollment& enrollment) override;
  [[nodiscard]] int count() const override;

 private:
  SqliteConnection& db_;
};

class SqliteEnrollmentOutcomesRepository final
    : public ports::IEnrollmentOutcomesRepository {
 public:
  explicit SqliteEnrollmentOutcomesRepository(SqliteConnection& connection)
      : db_(connection) {}
  std::expected<domain::Certificate, domain::Error> insert_certificate(
      const domain::Certificate& certificate) override;
  std::expected<domain::Attendance, domain::Error> insert_attendance(
      const domain::Attendance& attendance) override;
  std::expected<domain::AssessmentResult, domain::Error> insert_assessment(
      const domain::AssessmentResult& result) override;
  std::expected<domain::Payment, domain::Error> insert_payment(
      const domain::Payment& payment) override;
  [[nodiscard]] int certificate_count() const override;
  [[nodiscard]] int attendance_count() const override;
  [[nodiscard]] int assessment_count() const override;
  [[nodiscard]] int payment_count() const override;

 private:
  SqliteConnection& db_;
};

}  // namespace train::infra
