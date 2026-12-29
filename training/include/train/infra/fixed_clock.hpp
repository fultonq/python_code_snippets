#pragma once

#include "train/ports/i_clock.hpp"

namespace train::infra {

class FixedClock final : public ports::IClock {
 public:
  explicit FixedClock(domain::Days today) : today_(today) {}
  [[nodiscard]] domain::Days today() const override { return today_; }

 private:
  domain::Days today_;
};

}  // namespace train::infra
