#pragma once

#include "train/domain/types.hpp"

namespace train::ports {

/// DIP: services depend on time abstraction, not std::chrono::system_clock.
class IClock {
 public:
  virtual ~IClock() = default;
  [[nodiscard]] virtual domain::Days today() const = 0;
};

}  // namespace train::ports
