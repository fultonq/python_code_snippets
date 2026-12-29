#include "train/infra/sqlite_connection.hpp"

#include <sqlite3.h>

#include <stdexcept>

namespace train::infra {

SqliteConnection::SqliteConnection(std::string path) : path_(std::move(path)) {
  if (sqlite3_open(path_.c_str(), &db_) != SQLITE_OK) {
    const char* msg = db_ ? sqlite3_errmsg(db_) : "sqlite open failed";
    std::string err = msg;
    if (db_) {
      sqlite3_close(db_);
      db_ = nullptr;
    }
    throw std::runtime_error(err);
  }
  exec("PRAGMA foreign_keys = ON;");
}

SqliteConnection::~SqliteConnection() {
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

std::expected<void, domain::Error> SqliteConnection::exec(
    const std::string& sql) {
  char* err = nullptr;
  if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
    std::string msg = err ? err : "sqlite exec failed";
    sqlite3_free(err);
    return std::unexpected(domain::Error::persistence(msg));
  }
  return {};
}

std::expected<int, domain::Error> SqliteConnection::query_int(
    const std::string& sql) const {
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(domain::Error::persistence(sqlite3_errmsg(db_)));
  }
  int value = 0;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    value = sqlite3_column_int(stmt, 0);
  }
  sqlite3_finalize(stmt);
  return value;
}

void SqliteConnection::begin() {
  if (auto r = exec("BEGIN IMMEDIATE;"); !r) {
    throw std::runtime_error(r.error().message);
  }
}
void SqliteConnection::commit() {
  if (auto r = exec("COMMIT;"); !r) {
    throw std::runtime_error(r.error().message);
  }
}
void SqliteConnection::rollback() {
  if (auto r = exec("ROLLBACK;"); !r) {
    throw std::runtime_error(r.error().message);
  }
}

}  // namespace train::infra
