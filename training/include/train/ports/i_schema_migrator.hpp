#pragma once

#include "train/domain/errors.hpp"

#include <expected>

namespace train::ports {

/// SRP: schema lifecycle separate from repositories and seeders.
class ISchemaMigrator {
 public:
  virtual ~ISchemaMigrator() = default;
  virtual std::expected<void, domain::Error> migrate() = 0;
};

}  // namespace train::ports
