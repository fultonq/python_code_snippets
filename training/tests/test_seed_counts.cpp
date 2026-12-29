#include "train/app/composition_root.hpp"
#include "train/domain/types.hpp"

#include <filesystem>
#include <iostream>

int main() {
  const auto db_path =
      std::filesystem::temp_directory_path() / "train_erd_seed_test.db";
  std::filesystem::remove(db_path);

  train::app::CompositionRoot root(db_path.string());
  if (!root.migrator().migrate()) {
    std::cerr << "migrate failed\n";
    return 1;
  }
  auto counts = root.seeder().seed();
  if (!counts) {
    std::cerr << "seed failed: " << counts.error().message << '\n';
    return 1;
  }

  const auto& t = train::domain::kThreeYearTargets;
  int failures = 0;
  auto check = [&](const char* name, int got, int want) {
    if (got != want) {
      std::cerr << name << " got " << got << " want " << want << '\n';
      ++failures;
    }
  };
  check("location", counts->locations, t.locations);
  check("instructor", counts->instructors, t.instructors);
  check("course", counts->courses, t.courses);
  check("course_module", counts->course_modules, t.course_modules);
  check("course_offering", counts->course_offerings, t.course_offerings);
  check("teaching_assignment", counts->teaching_assignments,
        t.teaching_assignments);
  check("student", counts->students, t.students);
  check("enrollment", counts->enrollments, t.enrollments);
  check("certificate", counts->certificates, t.certificates);
  check("attendance", counts->attendance, t.attendance);
  check("assessment_result", counts->assessment_results,
        t.assessment_results);
  check("payment", counts->payments, t.payments);
  check("primary_total", counts->primary_total(), 1669);

  const int active = root.catalog().active_students().value_or(-1);
  const int former = root.catalog().former_students().value_or(-1);
  if (active + former != counts->students) {
    std::cerr << "active+former mismatch\n";
    ++failures;
  }
  if (active != 150 || former != 100) {
    std::cerr << "expected 150 active / 100 former, got " << active << "/"
              << former << '\n';
    ++failures;
  }

  auto again = root.seeder().seed();
  if (!again || again->primary_total() != 1669) {
    std::cerr << "idempotent seed failed\n";
    ++failures;
  }

  auto courses = root.catalog().list_courses();
  if (!courses || courses->size() != static_cast<std::size_t>(t.courses)) {
    std::cerr << "list_courses failed\n";
    ++failures;
  } else {
    auto mods = root.catalog().course_modules(courses->front().code);
    if (!mods || mods->size() != 4) {
      std::cerr << "course_modules failed\n";
      ++failures;
    }
    auto offs = root.catalog().course_offerings(courses->front().code);
    if (!offs || offs->size() != 6) {  // 3 years × 2 starts
      std::cerr << "course_offerings failed size="
                << (offs ? offs->size() : 0) << '\n';
      ++failures;
    } else {
      auto instructors =
          root.catalog().instructors_for_offering(offs->front().id);
      if (!instructors || instructors->empty()) {
        std::cerr << "instructors_for_offering empty\n";
        ++failures;
      }
      auto loc = root.catalog().location_for_offering(offs->front().id);
      if (!loc) {
        std::cerr << "location_for_offering failed\n";
        ++failures;
      } else {
        const std::string& city = loc->city;
        const bool corridor =
            city.find(", NJ") != std::string::npos ||
            city.find(", MD") != std::string::npos ||
            city.find(", MA") != std::string::npos ||
            city.find(", NY") != std::string::npos ||
            city.find(", PA") != std::string::npos ||
            city.find(", VA") != std::string::npos ||
            city.find(", NC") != std::string::npos ||
            city.find(", GA") != std::string::npos ||
            city.find(", FL") != std::string::npos ||
            city.find(", CT") != std::string::npos ||
            city.find(", DC") != std::string::npos;
        if (!corridor) {
          std::cerr << "location not in corridor: " << city << '\n';
          ++failures;
        }
      }
    }
  }

  std::filesystem::remove(db_path);
  if (failures) {
    std::cerr << failures << " failure(s)\n";
    return 1;
  }
  std::cout << "ok erd_primary_total=1669 solid_seed\n";
  return 0;
}
