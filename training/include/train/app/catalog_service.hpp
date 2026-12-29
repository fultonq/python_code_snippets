#pragma once

#include "train/ports/i_catalog_service.hpp"
#include "train/ports/i_course_repository.hpp"
#include "train/ports/i_enrollment_repository.hpp"
#include "train/ports/i_instructor_repository.hpp"
#include "train/ports/i_location_repository.hpp"
#include "train/ports/i_offering_repository.hpp"
#include "train/ports/i_student_repository.hpp"

namespace train::app {

class CatalogService final : public ports::ICatalogService {
 public:
  CatalogService(ports::ICourseRepository& courses,
                 ports::IOfferingRepository& offerings,
                 ports::ILocationRepository& locations,
                 ports::IInstructorRepository& instructors,
                 ports::IStudentRepository& students,
                 ports::IEnrollmentRepository& enrollments,
                 ports::IEnrollmentOutcomesRepository& outcomes)
      : courses_(courses),
        offerings_(offerings),
        locations_(locations),
        instructors_(instructors),
        students_(students),
        enrollments_(enrollments),
        outcomes_(outcomes) {}

  std::expected<std::vector<domain::Course>, domain::Error> list_courses()
      const override;
  std::expected<domain::Course, domain::Error> course_detail(
      const std::string& code) const override;
  std::expected<std::vector<domain::CourseModule>, domain::Error>
  course_modules(const std::string& code) const override;
  std::expected<std::vector<domain::CourseOffering>, domain::Error>
  course_offerings(const std::string& code) const override;
  std::expected<domain::Location, domain::Error> location_for_offering(
      std::int64_t offering_id) const override;
  std::expected<std::vector<domain::Instructor>, domain::Error>
  instructors_for_offering(std::int64_t offering_id) const override;
  std::expected<domain::CourseOffering, domain::Error> offering(
      std::int64_t offering_id) const override;
  std::expected<domain::InventoryCounts, domain::Error> inventory()
      const override;
  std::expected<int, domain::Error> active_students() const override;
  std::expected<int, domain::Error> former_students() const override;

 private:
  ports::ICourseRepository& courses_;
  ports::IOfferingRepository& offerings_;
  ports::ILocationRepository& locations_;
  ports::IInstructorRepository& instructors_;
  ports::IStudentRepository& students_;
  ports::IEnrollmentRepository& enrollments_;
  ports::IEnrollmentOutcomesRepository& outcomes_;
};

}  // namespace train::app
