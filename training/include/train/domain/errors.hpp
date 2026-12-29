#pragma once

#include <string>
#include <string_view>

namespace train::domain {

enum class ErrorCode {
  NotFound,
  Validation,
  Conflict,
  Persistence,
  Internal,
};

struct Error {
  ErrorCode code{ErrorCode::Internal};
  std::string message;

  static Error not_found(std::string_view what) {
    return {ErrorCode::NotFound, std::string(what)};
  }
  static Error validation(std::string_view what) {
    return {ErrorCode::Validation, std::string(what)};
  }
  static Error persistence(std::string_view what) {
    return {ErrorCode::Persistence, std::string(what)};
  }
};

}  // namespace train::domain
