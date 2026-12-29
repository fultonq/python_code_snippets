#pragma once

namespace train::ports {

/// SRP: transaction boundary only — repositories never open their own commits
/// during multi-step writes (seeding, enroll).
class IUnitOfWork {
 public:
  virtual ~IUnitOfWork() = default;
  virtual void begin() = 0;
  virtual void commit() = 0;
  virtual void rollback() = 0;
};

}  // namespace train::ports
