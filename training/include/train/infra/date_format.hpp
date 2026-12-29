#pragma once

#include "train/domain/types.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>

namespace train::infra {

inline domain::Days days_from_iso(const std::string& iso) {
  int y = 0, m = 0, d = 0;
  if (std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) != 3) {
    throw std::runtime_error("bad date: " + iso);
  }
  return std::chrono::year{y} / std::chrono::month{unsigned(m)} /
         std::chrono::day{unsigned(d)};
}

inline std::string iso_from_days(domain::Days day) {
  const auto ymd = std::chrono::year_month_day{day};
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", int(ymd.year()),
                unsigned(ymd.month()), unsigned(ymd.day()));
  return buf;
}

}  // namespace train::infra
