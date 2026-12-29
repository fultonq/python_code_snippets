#pragma once

#include "train/app/catalog_service.hpp"
#include "train/infra/sqlite_connection.hpp"
#include "train/infra/sqlite_repositories.hpp"
#include "train/infra/sqlite_schema_migrator.hpp"
#include "train/infra/three_year_seeder.hpp"
#include "train/ports/i_catalog_service.hpp"
#include "train/ports/i_data_seeder.hpp"
#include "train/ports/i_schema_migrator.hpp"

#include <memory>
#include <string>

namespace train::app {

class CompositionRoot {
 public:
  explicit CompositionRoot(std::string db_path);

  ports::ISchemaMigrator& migrator() { return migrator_; }
  ports::IDataSeeder& seeder() { return *seeder_; }
  ports::ICatalogService& catalog() { return catalog_; }
  infra::SqliteConnection& connection() { return connection_; }

 private:
  infra::SqliteConnection connection_;
  infra::SqliteSchemaMigrator migrator_;
  infra::SqliteLocationRepository locations_;
  infra::SqliteInstructorRepository instructors_;
  infra::SqliteCourseRepository courses_;
  infra::SqliteOfferingRepository offerings_;
  infra::SqliteStudentRepository students_;
  infra::SqliteEnrollmentRepository enrollments_;
  infra::SqliteEnrollmentOutcomesRepository outcomes_;
  CatalogService catalog_;
  std::unique_ptr<ports::IDataSeeder> seeder_;
};

}  // namespace train::app
