#pragma once

#include "train/domain/errors.hpp"
#include "train/domain/types.hpp"

#include <expected>

namespace train::ports {

/// ISP: enrollment aggregate writes only (parent of certificate/attendance/…).
class IEnrollmentRepository {
 public:
  virtual ~IEnrollmentRepository() = default;
  virtual std::expected<domain::Enrollment, domain::Error> insert(
      const domain::Enrollment& enrollment) = 0;
  [[nodiscard]] virtual int count() const = 0;
};

/// Enrollment outcome records from the ERD (awards / records / earns / receives).
class IEnrollmentOutcomesRepository {
 public:
  virtual ~IEnrollmentOutcomesRepository() = default;
  virtual std::expected<domain::Certificate, domain::Error> insert_certificate(
      const domain::Certificate& certificate) = 0;
  virtual std::expected<domain::Attendance, domain::Error> insert_attendance(
      const domain::Attendance& attendance) = 0;
  virtual std::expected<domain::AssessmentResult, domain::Error>
  insert_assessment(const domain::AssessmentResult& result) = 0;
  virtual std::expected<domain::Payment, domain::Error> insert_payment(
      const domain::Payment& payment) = 0;
  [[nodiscard]] virtual int certificate_count() const = 0;
  [[nodiscard]] virtual int attendance_count() const = 0;
  [[nodiscard]] virtual int assessment_count() const = 0;
  [[nodiscard]] virtual int payment_count() const = 0;
};

}  // namespace train::ports
