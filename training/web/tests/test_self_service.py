#!/usr/bin/env python3
"""Smoke tests for learner self-service services against the seeded DB."""

from __future__ import annotations

import sys
import tempfile
import unittest
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from services import (  # noqa: E402
    AccountService,
    CatalogService,
    PaymentService,
    RegistrationService,
    ServiceError,
)


class SelfServiceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        src = ROOT.parent / "data" / "training.db"
        if not src.exists():
            raise unittest.SkipTest("training.db missing — run train_seed first")
        cls.tmp = tempfile.NamedTemporaryFile(suffix=".db", delete=False)
        cls.tmp.close()
        cls.db = cls.tmp.name
        Path(cls.db).write_bytes(src.read_bytes())
        cls.as_of = date(2026, 2, 1)
        cls.accounts = AccountService(cls.db)
        cls.catalog = CatalogService(cls.db)
        cls.regs = RegistrationService(cls.db)
        cls.pays = PaymentService(cls.db)

    def test_sign_in_and_profile_update(self) -> None:
        profile = self.accounts.sign_in("STU-0001")
        self.assertEqual(profile["status"], "active")
        updated = self.accounts.update_profile(
            profile["id"], "Avery Jackson", "avery.demo@learners.example"
        )
        self.assertEqual(updated["email"], "avery.demo@learners.example")

    def test_catalog_has_open_offerings(self) -> None:
        courses = self.catalog.list_courses()
        self.assertEqual(len(courses), 24)
        detail = self.catalog.course_detail("TR01", as_of=self.as_of)
        self.assertTrue(detail["modules"])
        open_ones = [o for o in detail["offerings"] if o["can_register"]]
        self.assertTrue(open_ones, "expected open enrollment on 2026-02-01")

    def test_register_and_pay(self) -> None:
        student = self.accounts.sign_in("STU-0002")
        detail = self.catalog.course_detail("TR01", as_of=self.as_of)
        offering = next(o for o in detail["offerings"] if o["can_register"])
        result = self.regs.register(student["id"], offering["id"], as_of=self.as_of)
        self.assertEqual(result["status"], "booked")
        due = self.pays.outstanding(student["id"])
        self.assertTrue(any(d["id"] == result["enrollment_id"] for d in due))
        payment = self.pays.pay(
            student["id"], result["enrollment_id"], method="card", as_of=self.as_of
        )
        self.assertEqual(payment["status"], "settled")
        with self.assertRaises(ServiceError):
            self.pays.pay(
                student["id"], result["enrollment_id"], method="card", as_of=self.as_of
            )


if __name__ == "__main__":
    unittest.main()
