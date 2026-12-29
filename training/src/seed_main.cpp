#include "train/app/composition_root.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
  std::filesystem::path db_path = "training/data/training.db";
  if (argc > 1) {
    db_path = argv[1];
  }
  std::filesystem::create_directories(db_path.parent_path());

  try {
    if (std::filesystem::exists(db_path)) {
      std::filesystem::remove(db_path);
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
