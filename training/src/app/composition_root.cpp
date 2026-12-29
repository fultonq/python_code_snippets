#include "train/app/composition_root.hpp"

namespace train::app {

CompositionRoot::CompositionRoot(std::string db_path)
    : connection_(std::move(db_path)),
      migrator_(connection_),
      locations_(connection_),
      instructors_(connection_),
      courses_(connection_),
      offerings_(connection_),
      students_(connection_),
      enrollments_(connection_),
      outcomes_(connection_),
      catalog_(courses_, offerings_, locations_, instructors_, students_,
               enrollments_, outcomes_),
      seeder_(std::make_unique<infra::ThreeYearCatalogSeeder>(
          connection_, locations_, instructors_, courses_, offerings_,
          students_, enrollments_, outcomes_)) {}

}  // namespace train::app
