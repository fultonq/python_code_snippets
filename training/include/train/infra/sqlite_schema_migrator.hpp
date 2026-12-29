#pragma once

#include "train/infra/sqlite_connection.hpp"
#include "train/ports/i_schema_migrator.hpp"

namespace train::infra {

class SqliteSchemaMigrator final : public ports::ISchemaMigrator {
 public:
  explicit SqliteSchemaMigrator(SqliteConnection& connection)
      : connection_(connection) {}

  std::expected<void, domain::Error> migrate() override;

 private:
  SqliteConnection& connection_;
};

}  // namespace train::infra
