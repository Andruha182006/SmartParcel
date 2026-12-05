# Smart Parcel Tracker — Backend

FastAPI · SQLAlchemy 2.0 (async, asyncpg) · Alembic · PostgreSQL

## Architecture (Layers)

```text
HTTP ─► api/routers ─► services ─► repositories ─► models ─► PostgreSQL
            │              │
         api/deps       schemas (Pydantic)      core: config, security, exceptions
```

| Layer | Responsibility |
|---|---|
| `app/api` | Routers and dependencies (JWT, roles, service assembly). Contains zero business logic. |
| `app/services` | Business rules: PIN binding, access permissions, telemetry ingestion, alerts. Agnostic of HTTP. |
| `app/repositories` | The single place containing SQL queries (`select`, `insert ... on conflict`, `DISTINCT ON`). |
| `app/models` | ORM models: `users`, `trackers`, `records`, `tracker_diagnostics`, `alert_settings`. |
| `app/schemas` | Pydantic request/response schemas and validation. |
| `app/core`, `app/db` | Configuration, password/token hashing & JWT, exceptions, database engine, and session management. |

One transaction per request (`get_session`): commits on success, rolls back on any error.

## Running the Application

```bash
cp .env.example .env          # set JWT_SECRET and ADMIN_PASSWORD
docker compose up --build     # Postgres + migrations + API on :8000
# Swagger UI: http://localhost:8000/docs
```

Locally without Docker:
```bash
python -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
alembic upgrade head
uvicorn app.main:app --reload
```

Generate a new migration after modifying models: `alembic revision --autogenerate -m "description"`.

## Endpoints

| Method & Path | Access | Description |
|---|---|---|
| `POST /auth/register`, `/auth/login` | Public | `{login,password}` → `{login, role, access_token}` |
| `POST /auth/admin` | Admin | Administrator login |
| `GET /parcels` | Client/Admin | List user's parcels (admin sees all trackers) |
| `POST /parcels` | Client | Bind a tracker `{tracker_id, pin, name}` |
| `DELETE /parcels/{id}` | Owner/Admin | Unbind a tracker (resets alert settings) |
| `GET /parcels/{id}/records?limit=` | Owner/Admin | Telemetry records, ordered oldest to newest |
| `GET /parcels/{id}/diagnostics` | Owner/Admin | `{bmp,mpu,gps,spiffs}` |
| `POST /parcels/{id}/test` | Owner/Admin | `{type: ping｜sensors｜simulate}` → `{log:[...]}` |
| `GET/PUT /parcels/{id}/alerts` | Owner/Admin | Alert threshold settings (camelCase) |
| `GET/POST /admin/trackers`, `DELETE /admin/trackers/{id}` | Admin | Tracker registry management |
| `POST /admin/trackers/{id}/unbind` | Admin | Force unbind a tracker |
| `POST /admin/trackers/{id}/device-token` | Admin | Generate a new firmware device token |
| `GET /admin/overview` | Admin | System summary in a single query (replaces N+1 in `getAdminOverview`) |
| `POST /device/records` | Device | Telemetry ingestion; headers `X-Tracker-Id`, `X-Device-Token` |

Example payload from ESP32:
```json
{"records":[{"time":"2026-11-13T10:00:00Z","lat":50.45,"lng":30.52,"speed":40,
             "shock":false,"accel":9.9,"pitch":1.2,"roll":0.4,
             "temp":21.5,"pressure":1013.2,"boot_count":3}],
 "diagnostics":{"bmp":0,"mpu":0,"gps":301,"spiffs":0}}
```
Resending a record with the same `time` is ignored (idempotency). The `device_token` is displayed to the administrator once upon tracker creation; only its SHA-256 hash is stored in the database.

## Key Architectural Decisions

- **History isolation on ownership change.** Clients only see records created after binding (`bound_at`), whereas admins see all records. This prevents a new owner from viewing the previous owner's route.
- **PIN storage.** Stored in plaintext so the administrator can view and share it with the client. It serves as a one-time binding code rather than a password.
- **Unauthorized tracker access → 404** instead of `403`, to avoid leaking valid tracker IDs. Invalid PINs and non-existent IDs both return `401`.
- **Logins are normalized to lowercase** (`Ivan` = `ivan`). The frontend should use the `login` value returned in the response.
- `ENABLE_SIMULATION=false` by default — the "simulate shock" button is disabled in production (`403`).
- Diagnostic codes `301` and `402` are treated as warnings, while all other non-zero codes are treated as errors (see `WARN_CODES` in `services/telemetry.py`).

## Recommended Before Production

- Rate limiting on `/auth/*` and `POST /parcels` (a 4-digit PIN can be brute-forced in 10,000 attempts) — e.g., via `slowapi` or at the nginx layer.
- Retention/partitioning policy for `records` (at a 5-minute interval, this generates ~288 rows per tracker per day).
- Automated tests (`pytest` + `httpx.AsyncClient`) and CI pipeline.
