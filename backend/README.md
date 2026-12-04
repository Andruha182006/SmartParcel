# Smart Parcel Tracker — backend

FastAPI · SQLAlchemy 2.0 (async, asyncpg) · Alembic · PostgreSQL

## Архітектура (шари)

```
HTTP ─► api/routers ─► services ─► repositories ─► models ─► PostgreSQL
            │              │
         api/deps       schemas (Pydantic)      core: config, security, exceptions
```

| Шар | Відповідальність |
|---|---|
| `app/api` | Роутери й залежності (JWT, ролі, збірка сервісів). Жодної бізнес-логіки. |
| `app/services` | Бізнес-правила: прив'язка за PIN, права доступу, ingest телеметрії, тривоги. Не знають про HTTP. |
| `app/repositories` | Єдине місце з SQL-запитами (`select`, `insert ... on conflict`, `DISTINCT ON`). |
| `app/models` | ORM-моделі: `users`, `trackers`, `records`, `tracker_diagnostics`, `alert_settings`. |
| `app/schemas` | Pydantic-схеми запитів/відповідей і валідація. |
| `app/core`, `app/db` | Налаштування, хешування/JWT, винятки, engine і сесія. |

Транзакція — одна на запит (`get_session`): commit при успіху, rollback при будь-якій помилці.

## Запуск

```bash
cp .env.example .env          # задайте JWT_SECRET і ADMIN_PASSWORD
docker compose up --build     # Postgres + міграції + API на :8000
# Swagger: http://localhost:8000/docs
```

Локально без Docker:
```bash
python -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
alembic upgrade head
uvicorn app.main:app --reload
```

Нова міграція після зміни моделей: `alembic revision --autogenerate -m "опис"`.

## Ендпоінти

| Метод і шлях | Хто | Що робить |
|---|---|---|
| `POST /auth/register`, `/auth/login` | всі | `{login,password}` → `{login, role, access_token}` |
| `POST /auth/admin` | адмін | вхід адміністратора |
| `GET /parcels` | клієнт/адмін | мої посилки (адмін — усі трекери) |
| `POST /parcels` | клієнт | прив'язка `{tracker_id, pin, name}` |
| `DELETE /parcels/{id}` | власник/адмін | відв'язування (скидає тривоги) |
| `GET /parcels/{id}/records?limit=` | власник/адмін | записи, від старого до нового |
| `GET /parcels/{id}/diagnostics` | власник/адмін | `{bmp,mpu,gps,spiffs}` |
| `POST /parcels/{id}/test` | власник/адмін | `{type: ping｜sensors｜simulate}` → `{log:[...]}` |
| `GET/PUT /parcels/{id}/alerts` | власник/адмін | налаштування тривог (camelCase) |
| `GET/POST /admin/trackers`, `DELETE /admin/trackers/{id}` | адмін | реєстр трекерів |
| `POST /admin/trackers/{id}/unbind` | адмін | примусове відв'язування |
| `POST /admin/trackers/{id}/device-token` | адмін | новий токен для прошивки |
| `GET /admin/overview` | адмін | зведення одним запитом (замість N+1 у `getAdminOverview`) |
| `POST /device/records` | пристрій | ingest; заголовки `X-Tracker-Id`, `X-Device-Token` |

Приклад тіла для ESP32:
```json
{"records":[{"time":"2026-11-13T10:00:00Z","lat":50.45,"lng":30.52,"speed":40,
             "shock":false,"accel":9.9,"pitch":1.2,"roll":0.4,
             "temp":21.5,"pressure":1013.2,"boot_count":3}],
 "diagnostics":{"bmp":0,"mpu":0,"gps":301,"spiffs":0}}
```
Повторна відправка того ж `time` ігнорується (ідемпотентність). `device_token` показується адміністратору один раз при створенні трекера; у БД лежить лише SHA-256.

## Рішення, які варто знати

- **Історія при зміні власника.** Клієнт бачить записи лише з моменту прив'язки (`bound_at`); адмін — усі. Щоб новий власник не бачив маршрут попереднього.
- **PIN** зберігається відкрито, бо адміністратор має його бачити й передавати клієнту. Це одноразовий код прив'язки, а не пароль.
- **Чужий трекер → 404**, а не 403, щоб не розкривати існування ID. Хибний PIN і неіснуючий ID дають однакову 401.
- **Логіни нормалізуються до нижнього регістру** (`Ivan` = `ivan`). Фронтенд має брати `login` з відповіді.
- `ENABLE_SIMULATION=false` за замовчуванням — кнопка «симулювати удар» у продакшені вимкнена (403).
- Коди діагностики 301 і 402 вважаються попередженнями, решта ненульових — помилками (див. `WARN_CODES` у `services/telemetry.py`).

## Що ще варто додати перед продакшеном

- Rate-limit на `/auth/*` і `POST /parcels` (4-значний PIN перебирається за 10 000 спроб) — напр. `slowapi` або на рівні nginx.
- Політика зберігання/партиціонування `records` (при інтервалі 5 хв це ~288 рядків на трекер на добу).
- Автотести (pytest + httpx.AsyncClient) і CI.
