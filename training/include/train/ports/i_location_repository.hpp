#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>
#include <vector>

namespace train::ports {

class ILocationRepository {
 public:
  virtual ~ILocationRepository() = default;
  virtual std::expected<domain::Location, domain::Error> by_id(
      std::int64_t id) const = 0;
  virtual std::expected<std::vector<domain::Location>, domain::Error> all()
      const = 0;
  virtual std::expected<domain::Location, domain::Error> insert(
      const domain::Location& location) = 0;
  [[nodiscard]] virtual int count() const = 0;
};

}  // namespace train::ports
