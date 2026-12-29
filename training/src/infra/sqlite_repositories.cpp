#include "train/infra/sqlite_repositories.hpp"

#include "train/infra/date_format.hpp"

#include <sqlite3.h>

namespace train::infra {
namespace {

domain::Error persist_err(sqlite3* db) {
  return domain::Error::persistence(sqlite3_errmsg(db));
}

domain::Course read_course(sqlite3_stmt* stmt) {
  domain::Course c;
  c.id = sqlite3_column_int64(stmt, 0);
  c.code = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
  c.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
  c.description = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
  c.format = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
  c.duration_hours = sqlite3_column_int(stmt, 5);
  c.price.cents = sqlite3_column_int64(stmt, 6);
  c.price.currency =
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 7));
  c.prerequisites = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 8));
  c.objectives = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
  c.max_students = sqlite3_column_int(stmt, 10);
  return c;
}

domain::CourseOffering read_offering(sqlite3_stmt* stmt) {
  domain::CourseOffering o;
  o.id = sqlite3_column_int64(stmt, 0);
  o.course_id = sqlite3_column_int64(stmt, 1);
  o.location_id = sqlite3_column_int64(stmt, 2);
  o.start = days_from_iso(
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3)));
  o.end = days_from_iso(
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4)));
  o.enroll_open = days_from_iso(
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5)));
  o.enroll_close = days_from_iso(
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6)));
  if (sqlite3_column_type(stmt, 7) != SQLITE_NULL) {
    o.price_override = domain::Money{sqlite3_column_int64(stmt, 7), "USD"};
  }
  o.seats_remaining = sqlite3_column_int(stmt, 8);
  return o;
}

constexpr const char* kCourseSelect =
    "SELECT id,code,title,description,format,duration_hours,price_cents,"
    "currency,prerequisites,objectives,max_students FROM course";

constexpr const char* kOfferingSelect =
    "SELECT id,course_id,location_id,start_date,end_date,enroll_open,"
    "enroll_close,price_override_cents,seats_remaining FROM course_offering";

}  // namespace

std::expected<domain::Location, domain::Error> SqliteLocationRepository::by_id(
    std::int64_t id) const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT id,name,line1,line2,city,postal FROM location WHERE id=?";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, id);
  if (sqlite3_step(stmt) != SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return std::unexpected(domain::Error::not_found("location"));
  }
  domain::Location loc;
  loc.id = sqlite3_column_int64(stmt, 0);
  loc.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
  loc.line1 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
  loc.line2 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
  loc.city = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
  loc.postal = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
  sqlite3_finalize(stmt);
  return loc;
}

std::expected<std::vector<domain::Location>, domain::Error>
SqliteLocationRepository::all() const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT id,name,line1,line2,city,postal FROM location ORDER BY id";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  std::vector<domain::Location> out;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    domain::Location loc;
    loc.id = sqlite3_column_int64(stmt, 0);
    loc.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    loc.line1 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    loc.line2 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    loc.city = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    loc.postal = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
    out.push_back(std::move(loc));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::expected<domain::Location, domain::Error> SqliteLocationRepository::insert(
    const domain::Location& location) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO location(name,line1,line2,city,postal) VALUES(?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_text(stmt, 1, location.name.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, location.line1.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, location.line2.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, location.city.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 5, location.postal.c_str(), -1, SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Location saved = location;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteLocationRepository::count() const {
  return db_.query_int("SELECT COUNT(*) FROM location").value_or(0);
}

std::expected<domain::Instructor, domain::Error>
SqliteInstructorRepository::by_id(std::int64_t id) const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT id,name,title,credentials,bio,specialties,active "
      "FROM instructor WHERE id=?";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, id);
  if (sqlite3_step(stmt) != SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return std::unexpected(domain::Error::not_found("instructor"));
  }
  domain::Instructor i;
  i.id = sqlite3_column_int64(stmt, 0);
  i.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
  i.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
  i.credentials = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
  i.bio = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
  i.specialties = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
  i.active = sqlite3_column_int(stmt, 6) != 0;
  sqlite3_finalize(stmt);
  return i;
}

std::expected<std::vector<domain::Instructor>, domain::Error>
SqliteInstructorRepository::for_offering(std::int64_t offering_id) const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT i.id,i.name,i.title,i.credentials,i.bio,i.specialties,i.active "
      "FROM instructor i "
      "JOIN teaching_assignment ta ON ta.instructor_id=i.id "
      "WHERE ta.course_offering_id=? ORDER BY i.name";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, offering_id);
  std::vector<domain::Instructor> out;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    domain::Instructor i;
    i.id = sqlite3_column_int64(stmt, 0);
    i.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    i.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    i.credentials = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    i.bio = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    i.specialties = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
    i.active = sqlite3_column_int(stmt, 6) != 0;
    out.push_back(std::move(i));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::expected<domain::Instructor, domain::Error>
SqliteInstructorRepository::insert(const domain::Instructor& instructor) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO instructor(name,title,credentials,bio,specialties,active) "
      "VALUES(?,?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_text(stmt, 1, instructor.name.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, instructor.title.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, instructor.credentials.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, instructor.bio.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 5, instructor.specialties.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int(stmt, 6, instructor.active ? 1 : 0);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Instructor saved = instructor;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

std::expected<domain::TeachingAssignment, domain::Error>
SqliteInstructorRepository::assign(
    const domain::TeachingAssignment& assignment) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO teaching_assignment(course_offering_id,instructor_id,role) "
      "VALUES(?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, assignment.course_offering_id);
  sqlite3_bind_int64(stmt, 2, assignment.instructor_id);
  sqlite3_bind_text(stmt, 3, assignment.role.c_str(), -1, SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::TeachingAssignment saved = assignment;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteInstructorRepository::count() const {
  return db_.query_int("SELECT COUNT(*) FROM instructor").value_or(0);
}

int SqliteInstructorRepository::assignment_count() const {
  return db_.query_int("SELECT COUNT(*) FROM teaching_assignment").value_or(0);
}

std::expected<std::vector<domain::Course>, domain::Error>
SqliteCourseRepository::all() const {
  sqlite3_stmt* stmt = nullptr;
  std::string sql = std::string(kCourseSelect) + " ORDER BY code";
  if (sqlite3_prepare_v2(db_.raw(), sql.c_str(), -1, &stmt, nullptr) !=
      SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  std::vector<domain::Course> out;
  while (sqlite3_step(stmt) == SQLITE_ROW) out.push_back(read_course(stmt));
  sqlite3_finalize(stmt);
  return out;
}

std::expected<domain::Course, domain::Error> SqliteCourseRepository::by_id(
    std::int64_t id) const {
  sqlite3_stmt* stmt = nullptr;
  std::string sql = std::string(kCourseSelect) + " WHERE id=?";
  if (sqlite3_prepare_v2(db_.raw(), sql.c_str(), -1, &stmt, nullptr) !=
      SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, id);
  if (sqlite3_step(stmt) != SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return std::unexpected(domain::Error::not_found("course"));
  }
  auto c = read_course(stmt);
  sqlite3_finalize(stmt);
  return c;
}

std::expected<domain::Course, domain::Error> SqliteCourseRepository::by_code(
    const std::string& code) const {
  sqlite3_stmt* stmt = nullptr;
  std::string sql = std::string(kCourseSelect) + " WHERE code=?";
  if (sqlite3_prepare_v2(db_.raw(), sql.c_str(), -1, &stmt, nullptr) !=
      SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_text(stmt, 1, code.c_str(), -1, SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return std::unexpected(domain::Error::not_found("course"));
  }
  auto c = read_course(stmt);
  sqlite3_finalize(stmt);
  return c;
}

std::expected<std::vector<domain::CourseModule>, domain::Error>
SqliteCourseRepository::modules_for(std::int64_t course_id) const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT id,course_id,code,title,summary,sequence,hours FROM "
      "course_module WHERE course_id=? ORDER BY sequence";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, course_id);
  std::vector<domain::CourseModule> out;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    domain::CourseModule m;
    m.id = sqlite3_column_int64(stmt, 0);
    m.course_id = sqlite3_column_int64(stmt, 1);
    m.code = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    m.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    m.summary = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    m.sequence = sqlite3_column_int(stmt, 5);
    m.hours = sqlite3_column_int(stmt, 6);
    out.push_back(std::move(m));
  }
  sqlite3_finalize(stmt);
  return out;
}

std::expected<domain::Course, domain::Error> SqliteCourseRepository::insert(
    const domain::Course& course) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO course(code,title,description,format,duration_hours,"
      "price_cents,currency,prerequisites,objectives,max_students) "
      "VALUES(?,?,?,?,?,?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_text(stmt, 1, course.code.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, course.title.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, course.description.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, course.format.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int(stmt, 5, course.duration_hours);
  sqlite3_bind_int64(stmt, 6, course.price.cents);
  sqlite3_bind_text(stmt, 7, course.price.currency.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 8, course.prerequisites.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 9, course.objectives.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int(stmt, 10, course.max_students);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Course saved = course;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

std::expected<domain::CourseModule, domain::Error>
SqliteCourseRepository::insert_module(const domain::CourseModule& module) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO course_module(course_id,code,title,summary,sequence,hours) "
      "VALUES(?,?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, module.course_id);
  sqlite3_bind_text(stmt, 2, module.code.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, module.title.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, module.summary.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int(stmt, 5, module.sequence);
  sqlite3_bind_int(stmt, 6, module.hours);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::CourseModule saved = module;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteCourseRepository::course_count() const {
  return db_.query_int("SELECT COUNT(*) FROM course").value_or(0);
}

int SqliteCourseRepository::module_count() const {
  return db_.query_int("SELECT COUNT(*) FROM course_module").value_or(0);
}

std::expected<std::vector<domain::CourseOffering>, domain::Error>
SqliteOfferingRepository::for_course(std::int64_t course_id) const {
  sqlite3_stmt* stmt = nullptr;
  std::string sql = std::string(kOfferingSelect) +
                    " WHERE course_id=? ORDER BY start_date";
  if (sqlite3_prepare_v2(db_.raw(), sql.c_str(), -1, &stmt, nullptr) !=
      SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, course_id);
  std::vector<domain::CourseOffering> out;
  while (sqlite3_step(stmt) == SQLITE_ROW) out.push_back(read_offering(stmt));
  sqlite3_finalize(stmt);
  return out;
}

std::expected<domain::CourseOffering, domain::Error>
SqliteOfferingRepository::by_id(std::int64_t id) const {
  sqlite3_stmt* stmt = nullptr;
  std::string sql = std::string(kOfferingSelect) + " WHERE id=?";
  if (sqlite3_prepare_v2(db_.raw(), sql.c_str(), -1, &stmt, nullptr) !=
      SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, id);
  if (sqlite3_step(stmt) != SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return std::unexpected(domain::Error::not_found("course_offering"));
  }
  auto o = read_offering(stmt);
  sqlite3_finalize(stmt);
  return o;
}

std::expected<domain::CourseOffering, domain::Error>
SqliteOfferingRepository::insert(const domain::CourseOffering& offering) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO course_offering(course_id,location_id,start_date,end_date,"
      "enroll_open,enroll_close,price_override_cents,seats_remaining) "
      "VALUES(?,?,?,?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto start = iso_from_days(offering.start);
  const auto end = iso_from_days(offering.end);
  const auto open = iso_from_days(offering.enroll_open);
  const auto close = iso_from_days(offering.enroll_close);
  sqlite3_bind_int64(stmt, 1, offering.course_id);
  sqlite3_bind_int64(stmt, 2, offering.location_id);
  sqlite3_bind_text(stmt, 3, start.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, end.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 5, open.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 6, close.c_str(), -1, SQLITE_TRANSIENT);
  if (offering.price_override) {
    sqlite3_bind_int64(stmt, 7, offering.price_override->cents);
  } else {
    sqlite3_bind_null(stmt, 7);
  }
  sqlite3_bind_int(stmt, 8, offering.seats_remaining);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::CourseOffering saved = offering;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteOfferingRepository::count() const {
  return db_.query_int("SELECT COUNT(*) FROM course_offering").value_or(0);
}

std::expected<domain::Student, domain::Error> SqliteStudentRepository::by_id(
    std::int64_t id) const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT id,external_id,name,email,status,enrolled_since,departed_on "
      "FROM student WHERE id=?";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_bind_int64(stmt, 1, id);
  if (sqlite3_step(stmt) != SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return std::unexpected(domain::Error::not_found("student"));
  }
  domain::Student s;
  s.id = sqlite3_column_int64(stmt, 0);
  s.external_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
  s.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
  s.email = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
  s.status = domain::student_status_from(
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4)));
  s.enrolled_since = days_from_iso(
      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5)));
  if (sqlite3_column_type(stmt, 6) != SQLITE_NULL) {
    s.departed_on = days_from_iso(
        reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6)));
  }
  sqlite3_finalize(stmt);
  return s;
}

std::expected<domain::Student, domain::Error> SqliteStudentRepository::insert(
    const domain::Student& student) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO student(external_id,name,email,status,enrolled_since,"
      "departed_on) VALUES(?,?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto since = iso_from_days(student.enrolled_since);
  sqlite3_bind_text(stmt, 1, student.external_id.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, student.name.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, student.email.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, domain::to_string(student.status), -1,
                    SQLITE_STATIC);
  sqlite3_bind_text(stmt, 5, since.c_str(), -1, SQLITE_TRANSIENT);
  if (student.departed_on) {
    const auto dep = iso_from_days(*student.departed_on);
    sqlite3_bind_text(stmt, 6, dep.c_str(), -1, SQLITE_TRANSIENT);
  } else {
    sqlite3_bind_null(stmt, 6);
  }
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Student saved = student;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteStudentRepository::count() const {
  return db_.query_int("SELECT COUNT(*) FROM student").value_or(0);
}

int SqliteStudentRepository::count_by_status(
    domain::StudentStatus status) const {
  sqlite3_stmt* stmt = nullptr;
  const char* sql = "SELECT COUNT(*) FROM student WHERE status=?";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return 0;
  }
  sqlite3_bind_text(stmt, 1, domain::to_string(status), -1, SQLITE_STATIC);
  int value = 0;
  if (sqlite3_step(stmt) == SQLITE_ROW) value = sqlite3_column_int(stmt, 0);
  sqlite3_finalize(stmt);
  return value;
}

std::expected<domain::Enrollment, domain::Error>
SqliteEnrollmentRepository::insert(const domain::Enrollment& enrollment) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO enrollment(student_id,course_offering_id,booked_on,status) "
      "VALUES(?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto booked = iso_from_days(enrollment.booked_on);
  sqlite3_bind_int64(stmt, 1, enrollment.student_id);
  sqlite3_bind_int64(stmt, 2, enrollment.course_offering_id);
  sqlite3_bind_text(stmt, 3, booked.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, domain::to_string(enrollment.status), -1,
                    SQLITE_STATIC);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Enrollment saved = enrollment;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteEnrollmentRepository::count() const {
  return db_.query_int("SELECT COUNT(*) FROM enrollment").value_or(0);
}

std::expected<domain::Certificate, domain::Error>
SqliteEnrollmentOutcomesRepository::insert_certificate(
    const domain::Certificate& certificate) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO certificate(enrollment_id,certificate_number,issued_on,"
      "credential_name) VALUES(?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto issued = iso_from_days(certificate.issued_on);
  sqlite3_bind_int64(stmt, 1, certificate.enrollment_id);
  sqlite3_bind_text(stmt, 2, certificate.certificate_number.c_str(), -1,
                    SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, issued.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, certificate.credential_name.c_str(), -1,
                    SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Certificate saved = certificate;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

std::expected<domain::Attendance, domain::Error>
SqliteEnrollmentOutcomesRepository::insert_attendance(
    const domain::Attendance& attendance) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO attendance(enrollment_id,session_date,status) VALUES(?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto day = iso_from_days(attendance.session_date);
  sqlite3_bind_int64(stmt, 1, attendance.enrollment_id);
  sqlite3_bind_text(stmt, 2, day.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, attendance.status.c_str(), -1, SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Attendance saved = attendance;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

std::expected<domain::AssessmentResult, domain::Error>
SqliteEnrollmentOutcomesRepository::insert_assessment(
    const domain::AssessmentResult& result) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO assessment_result(enrollment_id,assessment_name,score,"
      "max_score,recorded_on) VALUES(?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto day = iso_from_days(result.recorded_on);
  sqlite3_bind_int64(stmt, 1, result.enrollment_id);
  sqlite3_bind_text(stmt, 2, result.assessment_name.c_str(), -1,
                    SQLITE_TRANSIENT);
  sqlite3_bind_double(stmt, 3, result.score);
  sqlite3_bind_double(stmt, 4, result.max_score);
  sqlite3_bind_text(stmt, 5, day.c_str(), -1, SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::AssessmentResult saved = result;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

std::expected<domain::Payment, domain::Error>
SqliteEnrollmentOutcomesRepository::insert_payment(
    const domain::Payment& payment) {
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO payment(enrollment_id,amount_cents,currency,paid_on,method,"
      "status) VALUES(?,?,?,?,?,?)";
  if (sqlite3_prepare_v2(db_.raw(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
    return std::unexpected(persist_err(db_.raw()));
  }
  const auto day = iso_from_days(payment.paid_on);
  sqlite3_bind_int64(stmt, 1, payment.enrollment_id);
  sqlite3_bind_int64(stmt, 2, payment.amount.cents);
  sqlite3_bind_text(stmt, 3, payment.amount.currency.c_str(), -1,
                    SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, day.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 5, payment.method.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 6, payment.status.c_str(), -1, SQLITE_TRANSIENT);
  if (sqlite3_step(stmt) != SQLITE_DONE) {
    sqlite3_finalize(stmt);
    return std::unexpected(persist_err(db_.raw()));
  }
  sqlite3_finalize(stmt);
  domain::Payment saved = payment;
  saved.id = sqlite3_last_insert_rowid(db_.raw());
  return saved;
}

int SqliteEnrollmentOutcomesRepository::certificate_count() const {
  return db_.query_int("SELECT COUNT(*) FROM certificate").value_or(0);
}
int SqliteEnrollmentOutcomesRepository::attendance_count() const {
  return db_.query_int("SELECT COUNT(*) FROM attendance").value_or(0);
}
int SqliteEnrollmentOutcomesRepository::assessment_count() const {
  return db_.query_int("SELECT COUNT(*) FROM assessment_result").value_or(0);
}
int SqliteEnrollmentOutcomesRepository::payment_count() const {
  return db_.query_int("SELECT COUNT(*) FROM payment").value_or(0);
}

}  // namespace train::infra
