#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>

namespace train::ports {

/// OCP: alternate seed strategies (demo, empty, three-year) without changing
/// composition root callers — inject IDataSeeder.
class IDataSeeder {
 public:
  virtual ~IDataSeeder() = default;
  virtual std::expected<domain::InventoryCounts, domain::Error> seed() = 0;
};

}  // namespace train::ports
