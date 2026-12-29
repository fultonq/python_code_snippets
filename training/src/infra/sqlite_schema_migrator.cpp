#include "train/infra/sqlite_schema_migrator.hpp"

namespace train::infra {

std::expected<void, domain::Error> SqliteSchemaMigrator::migrate() {
  // ERD tables: LOCATION, COURSE, COURSE_MODULE, COURSE_OFFERING, INSTRUCTOR,
  // TEACHING_ASSIGNMENT, STUDENT, ENROLLMENT, CERTIFICATE, ATTENDANCE,
  // ASSESSMENT_RESULT, PAYMENT.
  return connection_.exec(R"SQL(
CREATE TABLE IF NOT EXISTS location (
  id INTEGER PRIMARY KEY,
  name TEXT NOT NULL,
  line1 TEXT NOT NULL,
  line2 TEXT NOT NULL DEFAULT '',
  city TEXT NOT NULL,
  postal TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS instructor (
  id INTEGER PRIMARY KEY,
  name TEXT NOT NULL,
  title TEXT NOT NULL,
  credentials TEXT NOT NULL,
  bio TEXT NOT NULL,
  specialties TEXT NOT NULL,
  active INTEGER NOT NULL DEFAULT 1
);
CREATE TABLE IF NOT EXISTS course (
  id INTEGER PRIMARY KEY,
  code TEXT NOT NULL UNIQUE,
  title TEXT NOT NULL,
  description TEXT NOT NULL,
  format TEXT NOT NULL,
  duration_hours INTEGER NOT NULL,
  price_cents INTEGER NOT NULL,
  currency TEXT NOT NULL DEFAULT 'USD',
  prerequisites TEXT NOT NULL,
  objectives TEXT NOT NULL,
  max_students INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS course_module (
  id INTEGER PRIMARY KEY,
  course_id INTEGER NOT NULL REFERENCES course(id),
  code TEXT NOT NULL,
  title TEXT NOT NULL,
  summary TEXT NOT NULL,
  sequence INTEGER NOT NULL,
  hours INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS course_offering (
  id INTEGER PRIMARY KEY,
  course_id INTEGER NOT NULL REFERENCES course(id),
  location_id INTEGER NOT NULL REFERENCES location(id),
  start_date TEXT NOT NULL,
  end_date TEXT NOT NULL,
  enroll_open TEXT NOT NULL,
  enroll_close TEXT NOT NULL,
  price_override_cents INTEGER,
  seats_remaining INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS teaching_assignment (
  id INTEGER PRIMARY KEY,
  course_offering_id INTEGER NOT NULL REFERENCES course_offering(id),
  instructor_id INTEGER NOT NULL REFERENCES instructor(id),
  role TEXT NOT NULL DEFAULT 'lead',
  UNIQUE(course_offering_id, instructor_id)
);
CREATE TABLE IF NOT EXISTS student (
  id INTEGER PRIMARY KEY,
  external_id TEXT NOT NULL UNIQUE,
  name TEXT NOT NULL,
  email TEXT NOT NULL,
  status TEXT NOT NULL CHECK(status IN ('active','former')),
  enrolled_since TEXT NOT NULL,
  departed_on TEXT
);
CREATE TABLE IF NOT EXISTS enrollment (
  id INTEGER PRIMARY KEY,
  student_id INTEGER NOT NULL REFERENCES student(id),
  course_offering_id INTEGER NOT NULL REFERENCES course_offering(id),
  booked_on TEXT NOT NULL,
  status TEXT NOT NULL CHECK(status IN ('booked','completed','withdrawn','certified')),
  UNIQUE(student_id, course_offering_id)
);
CREATE TABLE IF NOT EXISTS certificate (
  id INTEGER PRIMARY KEY,
  enrollment_id INTEGER NOT NULL REFERENCES enrollment(id),
  certificate_number TEXT NOT NULL UNIQUE,
  issued_on TEXT NOT NULL,
  credential_name TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS attendance (
  id INTEGER PRIMARY KEY,
  enrollment_id INTEGER NOT NULL REFERENCES enrollment(id),
  session_date TEXT NOT NULL,
  status TEXT NOT NULL CHECK(status IN ('present','absent','excused'))
);
CREATE TABLE IF NOT EXISTS assessment_result (
  id INTEGER PRIMARY KEY,
  enrollment_id INTEGER NOT NULL REFERENCES enrollment(id),
  assessment_name TEXT NOT NULL,
  score REAL NOT NULL,
  max_score REAL NOT NULL,
  recorded_on TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS payment (
  id INTEGER PRIMARY KEY,
  enrollment_id INTEGER NOT NULL REFERENCES enrollment(id),
  amount_cents INTEGER NOT NULL,
  currency TEXT NOT NULL DEFAULT 'USD',
  paid_on TEXT NOT NULL,
  method TEXT NOT NULL,
  status TEXT NOT NULL CHECK(status IN ('settled','pending','refunded'))
);
CREATE INDEX IF NOT EXISTS idx_offering_course ON course_offering(course_id);
CREATE INDEX IF NOT EXISTS idx_module_course ON course_module(course_id);
CREATE INDEX IF NOT EXISTS idx_enrollment_offering ON enrollment(course_offering_id);
CREATE INDEX IF NOT EXISTS idx_student_status ON student(status);
CREATE INDEX IF NOT EXISTS idx_ta_offering ON teaching_assignment(course_offering_id);
CREATE INDEX IF NOT EXISTS idx_cert_enrollment ON certificate(enrollment_id);
)SQL");
}

}  // namespace train::infra
