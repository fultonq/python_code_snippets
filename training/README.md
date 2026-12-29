# Professional Training & Certification (Tcl/Tk + C++23)

Desktop catalog aligned to the 12-entity ERD: location, course, course_module,
course_offering, instructor, teaching_assignment, student, enrollment,
certificate, attendance, assessment_result, payment.

**Tcl/Tk desktop** (`train_app`) is the internal staff/admin console.
**Web portal** (`training/web`) is the learner self-service frontend (account,
registration, fee payment) over the same SQLite ERD.

Domain and persistence for the desktop path are C++23 behind SOLID ports.

## SOLID layout

| Principle | Application |
|-----------|-------------|
| **S**ingle Responsibility | Migrator, repositories, outcomes repo, seeder, catalog service, Tcl bridge |
| **O**pen/Closed | `IDataSeeder` / repository ports — swap strategies without rewriting callers |
| **L**iskov Substitution | SQLite adapters substitutable for port interfaces |
| **I**nterface Segregation | Narrow ports (`ICourseRepository`, `IEnrollmentOutcomesRepository`, `ICatalogService`) |
| **D**ependency Inversion | App/seeder depend on ports; `CompositionRoot` wires concretes |

## ERD inventory (3 years → 1669 rows)

| Entity | Count |
|--------|------:|
| location (NJ, MD, MA, NY, PA, VA, NC, GA, FL, CT, DC) | 12 |
| instructor | 40 |
| course | 24 |
| course_module | 96 |
| course_offering (2024–2026) | 144 |
| teaching_assignment | 180 |
| student (150 active + 100 former) | 250 |
| enrollment | 320 |
| certificate | 120 |
| attendance | 200 |
| assessment_result | 163 |
| payment | 120 |
| **Total** | **1669** |

## Build

```bash
cmake -S training -B training/build -DCMAKE_BUILD_TYPE=Release
cmake --build training/build -j
ctest --test-dir training/build --output-on-failure
```

## Seed & run

```bash
./training/build/train_seed training/data/training.db
./training/build/train_seed --reset training/data/training.db   # recreate
./training/build/train_app training/data/training.db
```

Existing databases are preserved by default (idempotent seed). Pass `--reset`
to delete and recreate. `train_app` needs a display. Headless checks:
`train_seed` and `train_test_seed`.

## Learner web portal (self-service)

```bash
pip install -r training/web/requirements.txt
# Optional: TRAIN_WEB_AS_OF opens enrollment windows from the 3-year seed
TRAIN_WEB_DB=training/data/training.db TRAIN_WEB_AS_OF=2026-02-01 \
  TRAIN_WEB_HOST=0.0.0.0 TRAIN_WEB_PORT=5080 \
  python3 training/web/app.py
```

Open `http://127.0.0.1:5080`. Demo sign-in: `STU-0001` or
`Avery.Jackson1@learners.example`.

```bash
python3 -m unittest training/web/tests/test_self_service.py -v
```
