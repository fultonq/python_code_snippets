#pragma once

#include "train/domain/errors.hpp"
#include "train/ports/i_unit_of_work.hpp"

#include <expected>
#include <memory>
#include <string>

struct sqlite3;

namespace train::infra {

class SqliteConnection : public ports::IUnitOfWork {
 public:
  explicit SqliteConnection(std::string path);
  ~SqliteConnection() override;

  SqliteConnection(const SqliteConnection&) = delete;
  SqliteConnection& operator=(const SqliteConnection&) = delete;

  [[nodiscard]] sqlite3* raw() const { return db_; }
  [[nodiscard]] const std::string& path() const { return path_; }

  std::expected<void, domain::Error> exec(const std::string& sql);
  [[nodiscard]] std::expected<int, domain::Error> query_int(
      const std::string& sql) const;

  void begin() override;
  void commit() override;
  void rollback() override;

 private:
  std::string path_;
  sqlite3* db_{nullptr};
};

}  // namespace train::infra
