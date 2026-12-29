#include "train/app/catalog_service.hpp"

namespace train::app {

std::expected<std::vector<domain::Course>, domain::Error>
CatalogService::list_courses() const {
  return courses_.all();
}

std::expected<domain::Course, domain::Error> CatalogService::course_detail(
    const std::string& code) const {
  return courses_.by_code(code);
}

std::expected<std::vector<domain::CourseModule>, domain::Error>
CatalogService::course_modules(const std::string& code) const {
  auto course = courses_.by_code(code);
  if (!course) return std::unexpected(course.error());
  return courses_.modules_for(course->id);
}

std::expected<std::vector<domain::CourseOffering>, domain::Error>
CatalogService::course_offerings(const std::string& code) const {
  auto course = courses_.by_code(code);
  if (!course) return std::unexpected(course.error());
  return offerings_.for_course(course->id);
}

std::expected<domain::Location, domain::Error>
CatalogService::location_for_offering(std::int64_t offering_id) const {
  auto offering = offerings_.by_id(offering_id);
  if (!offering) return std::unexpected(offering.error());
  return locations_.by_id(offering->location_id);
}

std::expected<std::vector<domain::Instructor>, domain::Error>
CatalogService::instructors_for_offering(std::int64_t offering_id) const {
  return instructors_.for_offering(offering_id);
}

std::expected<domain::CourseOffering, domain::Error> CatalogService::offering(
    std::int64_t offering_id) const {
  return offerings_.by_id(offering_id);
}

std::expected<domain::InventoryCounts, domain::Error>
CatalogService::inventory() const {
  domain::InventoryCounts c;
  c.locations = locations_.count();
  c.instructors = instructors_.count();
  c.courses = courses_.course_count();
  c.course_modules = courses_.module_count();
  c.course_offerings = offerings_.count();
  c.teaching_assignments = instructors_.assignment_count();
  c.students = students_.count();
  c.enrollments = enrollments_.count();
  c.certificates = outcomes_.certificate_count();
  c.attendance = outcomes_.attendance_count();
  c.assessment_results = outcomes_.assessment_count();
  c.payments = outcomes_.payment_count();
  return c;
}

std::expected<int, domain::Error> CatalogService::active_students() const {
  return students_.count_by_status(domain::StudentStatus::Active);
}

std::expected<int, domain::Error> CatalogService::former_students() const {
  return students_.count_by_status(domain::StudentStatus::Former);
}

}  // namespace train::app
