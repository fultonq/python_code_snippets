#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>
#include <string>
#include <vector>

namespace train::ports {

class ICatalogService {
 public:
  virtual ~ICatalogService() = default;

  virtual std::expected<std::vector<domain::Course>, domain::Error>
  list_courses() const = 0;
  virtual std::expected<domain::Course, domain::Error> course_detail(
      const std::string& code) const = 0;
  virtual std::expected<std::vector<domain::CourseModule>, domain::Error>
  course_modules(const std::string& code) const = 0;
  virtual std::expected<std::vector<domain::CourseOffering>, domain::Error>
  course_offerings(const std::string& code) const = 0;
  virtual std::expected<domain::Location, domain::Error> location_for_offering(
      std::int64_t offering_id) const = 0;
  virtual std::expected<std::vector<domain::Instructor>, domain::Error>
  instructors_for_offering(std::int64_t offering_id) const = 0;
  virtual std::expected<domain::CourseOffering, domain::Error> offering(
      std::int64_t offering_id) const = 0;
  virtual std::expected<domain::InventoryCounts, domain::Error> inventory()
      const = 0;
  virtual std::expected<int, domain::Error> active_students() const = 0;
  virtual std::expected<int, domain::Error> former_students() const = 0;
};

}  // namespace train::ports
