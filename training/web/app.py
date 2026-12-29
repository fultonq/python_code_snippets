#!/usr/bin/env python3
"""Learner self-service web portal for the training catalog.

Shares the SQLite ERD used by the Tcl/Tk staff desktop app.
Staff/admin workflows stay in train_app; learners use this portal for
account management, course registration, and fee payment.

    TRAIN_WEB_DB=training/data/training.db \\
    TRAIN_WEB_AS_OF=2026-02-01 \\
    python3 training/web/app.py
"""

from __future__ import annotations

import os
import sys
from pathlib import Path

from flask import (
    Flask,
    flash,
    redirect,
    render_template,
    request,
    session,
    url_for,
)

ROOT = Path(__file__).resolve().parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from services import (  # noqa: E402
    AccountService,
    CatalogService,
    PaymentService,
    RegistrationService,
    ServiceError,
    default_as_of,
)

DB_PATH = os.environ.get("TRAIN_WEB_DB", str(ROOT.parent / "data" / "training.db"))

app = Flask(__name__)
app.secret_key = os.environ.get("TRAIN_WEB_SECRET", "pathway-dev-secret-change-me")

accounts = AccountService(DB_PATH)
catalog = CatalogService(DB_PATH)
registrations = RegistrationService(DB_PATH)
payment_svc = PaymentService(DB_PATH)


def _as_of():
    return default_as_of()


def _student_id():
    return session.get("student_id")


def _require_login():
    if not _student_id():
        flash("Sign in to continue.", "warn")
        return redirect(url_for("sign_in", next=request.path))
    return None


@app.context_processor
def inject_globals():
    student = None
    sid = _student_id()
    if sid:
        try:
            student = accounts.profile(sid)
        except ServiceError:
            session.clear()
    return {
        "current_student": student,
        "portal_as_of": _as_of().isoformat(),
        "brand": "Pathway",
    }


@app.get("/")
def home():
    courses = catalog.list_courses()[:6]
    return render_template("home.html", featured=courses)


@app.route("/sign-in", methods=["GET", "POST"])
def sign_in():
    if request.method == "POST":
        try:
            profile = accounts.sign_in(request.form.get("identity", ""))
            session["student_id"] = profile["id"]
            flash(f"Welcome back, {profile['name'].split()[0]}.", "ok")
            nxt = request.args.get("next") or url_for("account")
            return redirect(nxt)
        except ServiceError as err:
            flash(str(err), "error")
    return render_template("sign_in.html")


@app.post("/sign-out")
def sign_out():
    session.clear()
    flash("Signed out.", "ok")
    return redirect(url_for("home"))


@app.get("/account")
def account():
    gate = _require_login()
    if gate:
        return gate
    profile = accounts.profile(_student_id())
    my = registrations.my_enrollments(_student_id())
    due = payment_svc.outstanding(_student_id())
    history = payment_svc.list_for_student(_student_id())
    return render_template(
        "account.html", profile=profile, enrollments=my, due=due, payments=history
    )


@app.route("/account/edit", methods=["GET", "POST"])
def account_edit():
    gate = _require_login()
    if gate:
        return gate
    profile = accounts.profile(_student_id())
    if request.method == "POST":
        try:
            profile = accounts.update_profile(
                _student_id(),
                request.form.get("name", ""),
                request.form.get("email", ""),
            )
            flash("Account updated.", "ok")
            return redirect(url_for("account"))
        except ServiceError as err:
            flash(str(err), "error")
    return render_template("account_edit.html", profile=profile)


@app.get("/courses")
def courses():
    return render_template("courses.html", courses=catalog.list_courses())


@app.get("/courses/<code>")
def course_detail(code: str):
    try:
        detail = catalog.course_detail(code, as_of=_as_of())
    except ServiceError as err:
        flash(str(err), "error")
        return redirect(url_for("courses"))
    enrolled_ids: set[int] = set()
    if _student_id():
        from db import session as db_session

        with db_session(DB_PATH) as conn:
            enrolled_ids = {
                int(row["course_offering_id"])
                for row in conn.execute(
                    "SELECT course_offering_id FROM enrollment WHERE student_id = ?",
                    (_student_id(),),
                )
            }
    return render_template(
        "course_detail.html", course=detail, enrolled_offering_ids=enrolled_ids
    )


@app.post("/register/<int:offering_id>")
def register(offering_id: int):
    gate = _require_login()
    if gate:
        return gate
    try:
        result = registrations.register(
            _student_id(), offering_id, as_of=_as_of()
        )
        flash(
            f"Registered for {result['course_code']} starting {result['start_date']}.",
            "ok",
        )
        return redirect(url_for("payments"))
    except ServiceError as err:
        flash(str(err), "error")
        return redirect(request.referrer or url_for("courses"))


@app.get("/payments")
def payments():
    gate = _require_login()
    if gate:
        return gate
    return render_template(
        "payments.html",
        due=payment_svc.outstanding(_student_id()),
        history=payment_svc.list_for_student(_student_id()),
    )


@app.post("/payments/<int:enrollment_id>")
def pay(enrollment_id: int):
    gate = _require_login()
    if gate:
        return gate
    method = request.form.get("method", "card")
    try:
        result = payment_svc.pay(
            _student_id(), enrollment_id, method=method, as_of=_as_of()
        )
        flash(
            f"Payment {result['status']} for {result['course_code']}: {result['amount']}.",
            "ok",
        )
    except ServiceError as err:
        flash(str(err), "error")
    return redirect(url_for("payments"))


def create_app() -> Flask:
    return app


if __name__ == "__main__":
    host = os.environ.get("TRAIN_WEB_HOST", "127.0.0.1")
    port = int(os.environ.get("TRAIN_WEB_PORT", "5080"))
    print(f"Pathway learner portal → http://{host}:{port}")
    print(f"DB: {DB_PATH}")
    print(f"Portal date (TRAIN_WEB_AS_OF): {_as_of().isoformat()}")
    app.run(host=host, port=port, debug=False)
