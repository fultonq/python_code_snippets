#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>
#include <string>
#include <vector>

namespace train::ports {

class ICourseRepository {
 public:
  virtual ~ICourseRepository() = default;
  virtual std::expected<std::vector<domain::Course>, domain::Error> all()
      const = 0;
  virtual std::expected<domain::Course, domain::Error> by_id(
      std::int64_t id) const = 0;
  virtual std::expected<domain::Course, domain::Error> by_code(
      const std::string& code) const = 0;
  virtual std::expected<std::vector<domain::CourseModule>, domain::Error>
  modules_for(std::int64_t course_id) const = 0;
  virtual std::expected<domain::Course, domain::Error> insert(
      const domain::Course& course) = 0;
  virtual std::expected<domain::CourseModule, domain::Error> insert_module(
      const domain::CourseModule& module) = 0;
  [[nodiscard]] virtual int course_count() const = 0;
  [[nodiscard]] virtual int module_count() const = 0;
};

}  // namespace train::ports
