#include "train/app/composition_root.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

namespace {

void print_usage(const char* argv0) {
  std::cerr << "Usage: " << argv0
            << " [--reset] [db_path]\n"
            << "  Default db_path: training/data/training.db\n"
            << "  Existing databases are preserved (idempotent seed).\n"
            << "  Pass --reset to delete and recreate the database.\n";
}

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path db_path = "training/data/training.db";
  bool reset = false;

  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      print_usage(argv[0]);
      return 0;
    }
    if (arg == "--reset") {
      reset = true;
      continue;
    }
    if (!arg.empty() && arg[0] == '-') {
      std::cerr << "unknown option: " << arg << '\n';
      print_usage(argv[0]);
      return 1;
    }
    db_path = std::string(arg);
  }

  try {
    if (const auto parent = db_path.parent_path(); !parent.empty()) {
      std::filesystem::create_directories(parent);
    }

    if (reset && std::filesystem::exists(db_path)) {
      std::filesystem::remove(db_path);
      std::cout << "Reset removed existing database " << db_path << '\n';
    }

    train::app::CompositionRoot root(db_path.string());
    auto migrated = root.migrator().migrate();
    if (!migrated) {
      std::cerr << "migrate failed: " << migrated.error().message << '\n';
      return 1;
    }
    auto counts = root.seeder().seed();
    if (!counts) {
      std::cerr << "seed failed: " << counts.error().message << '\n';
      return 1;
    }

    std::cout << "Seeded ERD catalog at " << db_path << '\n';
    std::cout << "location=" << counts->locations << '\n';
    std::cout << "instructor=" << counts->instructors << '\n';
    std::cout << "course=" << counts->courses << '\n';
    std::cout << "course_module=" << counts->course_modules << '\n';
    std::cout << "course_offering=" << counts->course_offerings << '\n';
    std::cout << "teaching_assignment=" << counts->teaching_assignments
              << '\n';
    std::cout << "student=" << counts->students << '\n';
    std::cout << "enrollment=" << counts->enrollments << '\n';
    std::cout << "certificate=" << counts->certificates << '\n';
    std::cout << "attendance=" << counts->attendance << '\n';
    std::cout << "assessment_result=" << counts->assessment_results << '\n';
    std::cout << "payment=" << counts->payments << '\n';
    std::cout << "primary_total=" << counts->primary_total() << '\n';

    auto active = root.catalog().active_students();
    auto former = root.catalog().former_students();
    std::cout << "students_active=" << active.value_or(-1) << '\n';
    std::cout << "students_former=" << former.value_or(-1) << '\n';

    if (counts->primary_total() != 1669) {
      std::cerr << "ERROR: expected primary_total 1669\n";
      return 2;
    }
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "fatal: " << ex.what() << '\n';
    return 1;
  }
}
