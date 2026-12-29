"""Application services for learner self-service (SRP per use-case)."""

from __future__ import annotations

from datetime import date
from typing import Any, Optional

from db import session


class ServiceError(Exception):
    """Domain/application failure surfaced to the web layer."""


def _money(cents: int, currency: str = "USD") -> str:
    return f"{cents / 100:.2f} {currency}"


def _as_of(as_of: Optional[date] = None) -> date:
    return as_of or date.today()


class AccountService:
    """Learner account lookup and profile updates."""

    def __init__(self, db_path: Optional[str] = None) -> None:
        self.db_path = db_path

    def sign_in(self, email_or_id: str) -> dict[str, Any]:
        key = email_or_id.strip()
        with session(self.db_path) as conn:
            row = conn.execute(
                """
                SELECT id, external_id, name, email, status, enrolled_since, departed_on
                FROM student
                WHERE lower(email) = lower(?) OR external_id = ?
                """,
                (key, key),
            ).fetchone()
            if row is None:
                raise ServiceError("No learner account matches that email or ID.")
            if row["status"] != "active":
                raise ServiceError("This learner account is marked former and cannot sign in.")
            return dict(row)

    def profile(self, student_id: int) -> dict[str, Any]:
        with session(self.db_path) as conn:
            row = conn.execute(
                "SELECT id, external_id, name, email, status, enrolled_since, departed_on "
                "FROM student WHERE id = ?",
                (student_id,),
            ).fetchone()
            if row is None:
                raise ServiceError("Account not found.")
            return dict(row)

    def update_profile(self, student_id: int, name: str, email: str) -> dict[str, Any]:
        name = name.strip()
        email = email.strip()
        if not name or "@" not in email:
            raise ServiceError("Provide a display name and a valid email.")
        with session(self.db_path) as conn:
            clash = conn.execute(
                "SELECT id FROM student WHERE lower(email)=lower(?) AND id<>?",
                (email, student_id),
            ).fetchone()
            if clash:
                raise ServiceError("That email is already used by another account.")
            conn.execute(
                "UPDATE student SET name = ?, email = ? WHERE id = ?",
                (name, email, student_id),
            )
        return self.profile(student_id)


class CatalogService:
    """Public course catalog for self-service browsing."""

    def __init__(self, db_path: Optional[str] = None) -> None:
        self.db_path = db_path

    def list_courses(self) -> list[dict[str, Any]]:
        with session(self.db_path) as conn:
            rows = conn.execute(
                """
                SELECT id, code, title, description, format, duration_hours,
                       price_cents, currency, prerequisites, objectives, max_students
                FROM course ORDER BY code
                """
            ).fetchall()
            return [
                {
                    **dict(r),
                    "price": _money(r["price_cents"], r["currency"]),
                }
                for r in rows
            ]

    def course_detail(self, code: str, as_of: Optional[date] = None) -> dict[str, Any]:
        today = _as_of(as_of)
        with session(self.db_path) as conn:
            course = conn.execute(
                "SELECT * FROM course WHERE code = ?", (code,)
            ).fetchone()
            if course is None:
                raise ServiceError(f"Course {code} not found.")
            modules = conn.execute(
                """
                SELECT code, title, summary, sequence, hours
                FROM course_module WHERE course_id = ? ORDER BY sequence
                """,
                (course["id"],),
            ).fetchall()
            offerings = conn.execute(
                """
                SELECT o.id, o.start_date, o.end_date, o.enroll_open, o.enroll_close,
                       o.price_override_cents, o.seats_remaining,
                       l.name AS location_name, l.city,
                       c.price_cents, c.currency
                FROM course_offering o
                JOIN location l ON l.id = o.location_id
                JOIN course c ON c.id = o.course_id
                WHERE o.course_id = ?
                ORDER BY o.start_date
                """,
                (course["id"],),
            ).fetchall()
            result_offerings = []
            for o in offerings:
                cents = o["price_override_cents"] or o["price_cents"]
                open_ = o["enroll_open"] <= today.isoformat() <= o["enroll_close"]
                result_offerings.append(
                    {
                        **dict(o),
                        "price": _money(cents, o["currency"]),
                        "price_cents": cents,
                        "enrollment_open": open_,
                        "can_register": open_ and o["seats_remaining"] > 0,
                    }
                )
            instructors = conn.execute(
                """
                SELECT DISTINCT i.name, i.title, i.credentials, i.bio, i.specialties
                FROM instructor i
                JOIN teaching_assignment ta ON ta.instructor_id = i.id
                JOIN course_offering o ON o.id = ta.course_offering_id
                WHERE o.course_id = ?
                ORDER BY i.name
                """,
                (course["id"],),
            ).fetchall()
            return {
                **dict(course),
                "price": _money(course["price_cents"], course["currency"]),
                "modules": [dict(m) for m in modules],
                "offerings": result_offerings,
                "instructors": [dict(i) for i in instructors],
            }


class RegistrationService:
    """Course registration against course_offering / enrollment."""

    def __init__(self, db_path: Optional[str] = None) -> None:
        self.db_path = db_path

    def my_enrollments(self, student_id: int) -> list[dict[str, Any]]:
        with session(self.db_path) as conn:
            rows = conn.execute(
                """
                SELECT e.id, e.status, e.booked_on,
                       c.code, c.title,
                       o.start_date, o.end_date, o.enroll_close,
                       COALESCE(o.price_override_cents, c.price_cents) AS price_cents,
                       c.currency,
                       l.name AS location_name,
                       (SELECT COUNT(*) FROM payment p
                          WHERE p.enrollment_id = e.id AND p.status = 'settled') AS settled_payments
                FROM enrollment e
                JOIN course_offering o ON o.id = e.course_offering_id
                JOIN course c ON c.id = o.course_id
                JOIN location l ON l.id = o.location_id
                WHERE e.student_id = ?
                ORDER BY o.start_date DESC
                """,
                (student_id,),
            ).fetchall()
            out = []
            for r in rows:
                out.append(
                    {
                        **dict(r),
                        "price": _money(r["price_cents"], r["currency"]),
                        "balance_due": r["settled_payments"] == 0
                        and r["status"] != "withdrawn",
                    }
                )
            return out

    def register(
        self, student_id: int, offering_id: int, as_of: Optional[date] = None
    ) -> dict[str, Any]:
        today = _as_of(as_of)
        with session(self.db_path) as conn:
            student = conn.execute(
                "SELECT id, status FROM student WHERE id = ?", (student_id,)
            ).fetchone()
            if student is None or student["status"] != "active":
                raise ServiceError("Only active learners can register.")

            offering = conn.execute(
                """
                SELECT o.*, c.code, c.title, c.price_cents, c.currency
                FROM course_offering o
                JOIN course c ON c.id = o.course_id
                WHERE o.id = ?
                """,
                (offering_id,),
            ).fetchone()
            if offering is None:
                raise ServiceError("Offering not found.")
            if not (
                offering["enroll_open"]
                <= today.isoformat()
                <= offering["enroll_close"]
            ):
                raise ServiceError(
                    "Enrollment is closed for this offering "
                    f"({offering['enroll_open']} → {offering['enroll_close']})."
                )
            if offering["seats_remaining"] <= 0:
                raise ServiceError("This offering is full.")

            existing = conn.execute(
                """
                SELECT id FROM enrollment
                WHERE student_id = ? AND course_offering_id = ?
                """,
                (student_id, offering_id),
            ).fetchone()
            if existing:
                raise ServiceError("You are already registered for this offering.")

            cur = conn.execute(
                """
                INSERT INTO enrollment(student_id, course_offering_id, booked_on, status)
                VALUES (?, ?, ?, 'booked')
                """,
                (student_id, offering_id, today.isoformat()),
            )
            conn.execute(
                "UPDATE course_offering SET seats_remaining = seats_remaining - 1 "
                "WHERE id = ? AND seats_remaining > 0",
                (offering_id,),
            )
            enrollment_id = cur.lastrowid
            return {
                "enrollment_id": enrollment_id,
                "course_code": offering["code"],
                "course_title": offering["title"],
                "start_date": offering["start_date"],
                "status": "booked",
            }


class PaymentService:
    """Fee payment against enrollment → payment ERD entity."""

    def __init__(self, db_path: Optional[str] = None) -> None:
        self.db_path = db_path

    def list_for_student(self, student_id: int) -> list[dict[str, Any]]:
        with session(self.db_path) as conn:
            rows = conn.execute(
                """
                SELECT p.id, p.amount_cents, p.currency, p.paid_on, p.method, p.status,
                       e.id AS enrollment_id, c.code, c.title
                FROM payment p
                JOIN enrollment e ON e.id = p.enrollment_id
                JOIN course_offering o ON o.id = e.course_offering_id
                JOIN course c ON c.id = o.course_id
                WHERE e.student_id = ?
                ORDER BY p.paid_on DESC, p.id DESC
                """,
                (student_id,),
            ).fetchall()
            return [
                {**dict(r), "amount": _money(r["amount_cents"], r["currency"])}
                for r in rows
            ]

    def outstanding(self, student_id: int) -> list[dict[str, Any]]:
        enrollments = RegistrationService(self.db_path).my_enrollments(student_id)
        return [e for e in enrollments if e["balance_due"]]

    def pay(
        self,
        student_id: int,
        enrollment_id: int,
        method: str = "card",
        as_of: Optional[date] = None,
    ) -> dict[str, Any]:
        today = _as_of(as_of)
        method = method.strip().lower()
        if method not in {"card", "invoice", "voucher"}:
            raise ServiceError("Payment method must be card, invoice, or voucher.")

        with session(self.db_path) as conn:
            row = conn.execute(
                """
                SELECT e.id, e.student_id, e.status,
                       COALESCE(o.price_override_cents, c.price_cents) AS price_cents,
                       c.currency, c.code, c.title
                FROM enrollment e
                JOIN course_offering o ON o.id = e.course_offering_id
                JOIN course c ON c.id = o.course_id
                WHERE e.id = ?
                """,
                (enrollment_id,),
            ).fetchone()
            if row is None or row["student_id"] != student_id:
                raise ServiceError("Enrollment not found for this account.")
            if row["status"] == "withdrawn":
                raise ServiceError("Cannot pay for a withdrawn enrollment.")

            settled = conn.execute(
                """
                SELECT id FROM payment
                WHERE enrollment_id = ? AND status = 'settled'
                """,
                (enrollment_id,),
            ).fetchone()
            if settled:
                raise ServiceError("This enrollment is already paid.")

            status = "settled" if method != "invoice" else "pending"
            cur = conn.execute(
                """
                INSERT INTO payment(enrollment_id, amount_cents, currency, paid_on, method, status)
                VALUES (?, ?, ?, ?, ?, ?)
                """,
                (
                    enrollment_id,
                    row["price_cents"],
                    row["currency"],
                    today.isoformat(),
                    method,
                    status,
                ),
            )
            return {
                "payment_id": cur.lastrowid,
                "amount": _money(row["price_cents"], row["currency"]),
                "method": method,
                "status": status,
                "course_code": row["code"],
                "course_title": row["title"],
            }


def default_as_of() -> date:
    """Portal clock: mid-window in the seeded catalog so self-service demos work."""
    import os

    raw = os.environ.get("TRAIN_WEB_AS_OF", "2026-02-01")
    y, m, d = (int(p) for p in raw.split("-"))
    return date(y, m, d)
