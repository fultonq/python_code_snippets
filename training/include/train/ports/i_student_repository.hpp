#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>
#include <vector>

namespace train::ports {

class IStudentRepository {
 public:
  virtual ~IStudentRepository() = default;
  virtual std::expected<domain::Student, domain::Error> by_id(
      std::int64_t id) const = 0;
  virtual std::expected<domain::Student, domain::Error> insert(
      const domain::Student& student) = 0;
  [[nodiscard]] virtual int count() const = 0;
  [[nodiscard]] virtual int count_by_status(
      domain::StudentStatus status) const = 0;
};

}  // namespace train::ports
