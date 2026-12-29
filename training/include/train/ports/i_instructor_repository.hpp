#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>
#include <vector>

namespace train::ports {

class IInstructorRepository {
 public:
  virtual ~IInstructorRepository() = default;
  virtual std::expected<domain::Instructor, domain::Error> by_id(
      std::int64_t id) const = 0;
  virtual std::expected<std::vector<domain::Instructor>, domain::Error>
  for_offering(std::int64_t offering_id) const = 0;
  virtual std::expected<domain::Instructor, domain::Error> insert(
      const domain::Instructor& instructor) = 0;
  virtual std::expected<domain::TeachingAssignment, domain::Error>
  assign(const domain::TeachingAssignment& assignment) = 0;
  [[nodiscard]] virtual int count() const = 0;
  [[nodiscard]] virtual int assignment_count() const = 0;
};

}  // namespace train::ports
