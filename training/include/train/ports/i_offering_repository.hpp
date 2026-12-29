#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>
#include <vector>

namespace train::ports {

class IOfferingRepository {
 public:
  virtual ~IOfferingRepository() = default;
  virtual std::expected<std::vector<domain::CourseOffering>, domain::Error>
  for_course(std::int64_t course_id) const = 0;
  virtual std::expected<domain::CourseOffering, domain::Error> by_id(
      std::int64_t id) const = 0;
  virtual std::expected<domain::CourseOffering, domain::Error> insert(
      const domain::CourseOffering& offering) = 0;
  [[nodiscard]] virtual int count() const = 0;
};

}  // namespace train::ports
