#pragma once

#include "train/domain/types.hpp"
#include "train/ports/i_course_repository.hpp"
#include "train/ports/i_data_seeder.hpp"
#include "train/ports/i_enrollment_repository.hpp"
#include "train/ports/i_instructor_repository.hpp"
#include "train/ports/i_location_repository.hpp"
#include "train/ports/i_offering_repository.hpp"
#include "train/ports/i_student_repository.hpp"
#include "train/ports/i_unit_of_work.hpp"

#include <cstdint>

namespace train::infra {

class ThreeYearCatalogSeeder final : public ports::IDataSeeder {
 public:
  ThreeYearCatalogSeeder(ports::IUnitOfWork& uow,
                         ports::ILocationRepository& locations,
                         ports::IInstructorRepository& instructors,
                         ports::ICourseRepository& courses,
                         ports::IOfferingRepository& offerings,
                         ports::IStudentRepository& students,
                         ports::IEnrollmentRepository& enrollments,
                         ports::IEnrollmentOutcomesRepository& outcomes,
                         domain::InventoryCounts targets =
                             domain::kThreeYearTargets,
                         std::uint32_t rng_seed = 20261229)
      : uow_(uow),
        locations_(locations),
        instructors_(instructors),
        courses_(courses),
        offerings_(offerings),
        students_(students),
        enrollments_(enrollments),
        outcomes_(outcomes),
        targets_(targets),
        rng_seed_(rng_seed) {}

  std::expected<domain::InventoryCounts, domain::Error> seed() override;

 private:
  ports::IUnitOfWork& uow_;
  ports::ILocationRepository& locations_;
  ports::IInstructorRepository& instructors_;
  ports::ICourseRepository& courses_;
  ports::IOfferingRepository& offerings_;
  ports::IStudentRepository& students_;
  ports::IEnrollmentRepository& enrollments_;
  ports::IEnrollmentOutcomesRepository& outcomes_;
  domain::InventoryCounts targets_;
  std::uint32_t rng_seed_;
};

}  // namespace train::infra
