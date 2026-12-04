# 02 — Архітектура вебдодатку, класів та БД

> Backend (FastAPI) та Frontend (static SPA). Містить component diagram, UML class diagram,
> ERD базі даних та опис фронтенд-структури.

---

## 1. Backend Component Diagram

Шарова архітектура: `HTTP → routers → services → repositories → models → PostgreSQL`.
Бізнес-логіка не знає про HTTP, репозиторії — єдине місце з SQL.

```mermaid
flowchart TB
    subgraph http["HTTP / API layer — app/api"]
        cors["CORSMiddleware<br/>+ errors, rate limit"]
        r_auth["auth router<br/>/auth/*"]
        r_dev["device router<br/>/device/claim, /device/records"]
        r_parcels["parcels router<br/>/parcels/{id}/*"]
        r_admin["admin router<br/>/admin/*"]
        deps["deps.py<br/>JWT decode, service wiring"]
        schemas["schemas<br/>Pydantic DTO"]
    end

    subgraph biz["Business rules — app/services"]
        s_auth["AuthService<br/>register / login / admin"]
        s_tracker["TrackerService<br/>claim, bind, unbind, rotate"]
        s_telemetry["TelemetryService<br/>ingest, records, tests"]
        s_access["AccessService<br/>ensure_access()"]
        s_alert["AlertService<br/>alert settings"]
    end

    subgraph data["SQL layer — app/repositories"]
        rep_user["UserRepository"]
        rep_tracker["TrackerRepository"]
        rep_record["RecordRepository"]
    end

    subgraph core["Core cross-cutting — app/core"]
        security["security.py<br/>Argon2/bcrypt, JWT,<br/>device token hash, safe_equal"]
        exceptions["exceptions.py<br/>AppError → HTTP"]
        rate["rate_limit.py<br/>claim limiter"]
        config["config.py<br/>Settings"]
    end

    subgraph db["Data — app/models"]
        m_user["User"]
        m_tracker["Tracker"]
        m_record["Record"]
        m_diag["TrackerDiagnostics"]
        m_alert["AlertSettings"]
    end

    pg[("PostgreSQL")]

    cors --> r_auth
    cors --> r_dev
    cors --> r_parcels
    cors --> r_admin
    r_auth --> deps
    r_dev --> deps
    r_parcels --> deps
    r_admin --> deps
    r_auth -.->|"validate"| schemas
    r_dev -.->|"validate"| schemas
    r_parcels -.->|"validate"| schemas

    deps --> s_auth
    deps --> s_tracker
    deps --> s_telemetry
    s_auth --> s_access
    s_tracker --> s_access
    s_telemetry --> s_access
    r_parcels -.-> s_alert

    s_auth --> rep_user
    s_tracker --> rep_tracker
    s_telemetry --> rep_record
    s_telemetry -.-> rep_tracker

    rep_user --> m_user
    rep_tracker --> m_tracker
    rep_record --> m_record
    s_telemetry -.-> m_diag
    s_tracker -.-> m_alert

    m_user --> pg
    m_tracker --> pg
    m_record --> pg
    m_diag --> pg
    m_alert --> pg

    security -.-> s_auth
    security -.-> s_tracker
    exceptions -.-> cors
    rate -.-> r_dev
    config -.-> biz
```

| Шар | Модуль | Відповідальність | Обмеження |
|---|---|---|---|
| API | `api/routers/*` | Маршрути, коди статусів, заголовки | Не містить SQL |
| API | `api/deps.py` | JWT → `User`, створення сервісів | Не містить бізнес-логіки |
| Biz | `services/*` | Правила, транзакційна валідність | Не знає про HTTP |
| Data | `repositories/*` | SQL, batch insert, `on conflict` | Єдине місце з `select/insert` |
| Core | `core/*` | Безпека, помилки, rate limit, конфіг | Без бізнес-правил |

---

## 2. UML Class Diagram (бізнес-логіка + моделі)

> Моделі даних = SQLAlchemy `Base`. Сервіси інжектяться через `deps.py`.

```mermaid
classDiagram
    class UserRole {
        <<enumeration>>
        client
        admin
    }

    class User {
        +int id
        +string login
        +string password_hash
        +UserRole role
        +datetime created_at
    }

    class Tracker {
        +string id
        +string pin
        +string? device_token_hash
        +int? owner_id
        +string? label
        +datetime? bound_at
        +datetime created_at
    }

    class Record {
        +int id
        +string tracker_id
        +datetime time
        +float? lat
        +float? lng
        +float speed
        +bool shock
        +float accel
        +float pitch
        +float roll
        +float? temp
        +float? pressure
        +int boot_count
    }

    class TrackerDiagnostics {
        +string tracker_id
        +int bmp
        +int mpu
        +int gps
        +int spiffs
        +datetime updated_at
    }

    class AlertSettings {
        +string tracker_id
        +bool enabled
        +float temp_max
        +float? temp_min
        +int max_shocks
        +float shock_threshold
    }

    class UserRepository {
        +get_by_login(login)
        +add(user)
    }

    class TrackerRepository {
        +get(id, for_update)
        +list_all()
        +list_by_owner(owner_id)
        +add(tracker)
        +delete(tracker)
    }

    class RecordRepository {
        +list_for_tracker(id, since, limit)
        +latest(id)
        +bulk_insert(id, rows)
        +latest_for_trackers(ids)
        +shock_counts_since(ids, since)
    }

    class AuthService {
        +register(login, password)
        +login(login, password)
        +ensure_admin(login, password)
    }

    class TrackerService {
        +create(tracker_id, pin)
        +delete(tracker_id)
        +rotate_device_token(tracker_id)
        +claim_device(tracker_id, pin)
        +my_parcels(user)
        +bind(user, tracker_id, pin, name)
        +unbind(user, tracker_id)
    }

    class TelemetryService {
        +authenticate_device(tracker_id, token)
        +ingest(tracker_id, token, payload)
        +get_records(user, tracker_id, limit)
        +get_diagnostics(user, tracker_id)
        +run_test(user, tracker_id, type)
    }

    class AccessService {
        +ensure_access(tracker, user)
    }

    User --> UserRole
    Tracker o-- UserRepository
    Record o-- RecordRepository
    Tracker o-- TrackerRepository

    User "1" --> "0..*" Tracker : owns
    Tracker "1" *-- "1" TrackerDiagnostics : diagnostics
    Tracker "1" *-- "1" AlertSettings : alerts
    Tracker "1" --> "0..*" Record : records

    AuthService --> UserRepository
    TrackerService --> TrackerRepository
    TelemetryService --> RecordRepository
    TelemetryService --> TrackerRepository
    TrackerService ..> AccessService
    TelemetryService ..> AccessService
```

### Основні контракти (DTO)

| Схема | Поля | Використання |
|---|---|---|
| `DeviceClaimIn` | `pin: str` | `POST /device/claim` |
| `DeviceClaimOut` | `device_token: str` | claim response (один раз) |
| `RecordIn` | time, lat, lng, speed, shock, accel, pitch, roll, temp, pressure, boot_count | телеметрія (device ingest) |
| `DiagnosticsIn` | bmp, mpu, gps, spiffs | коди здоров'я модулів |
| `DeviceIngest` | `records[1..100]`, `diagnostics?` | тіло `POST /device/records` |
| `DeviceIngestResult` | `accepted`, `duplicates` | підсумок інгесту |
| `ParcelOut` | `id`, `name` | список посилок клієнта |
| `TrackerAdminOut` | id, pin, owner, created_at, bound_at | адмін-реєстр |

---

## 3. ERD (Схема бази даних)

```mermaid
erDiagram
    USERS ||--o{ TRACKERS : owns
    TRACKERS ||--o{ RECORDS : has
    TRACKERS ||--|| TRACKER_DIAGNOSTICS : reports
    TRACKERS ||--|| ALERT_SETTINGS : configures

    USERS {
        int id PK
        string login "unique"
        string password_hash
        string role "client|admin"
        datetime created_at
    }

    TRACKERS {
        string id PK "PARCEL-001"
        string pin "4 digits"
        string device_token_hash "nullable, sha256"
        int owner_id FK "nullable"
        string label "nullable"
        datetime bound_at "nullable"
        datetime created_at
    }

    RECORDS {
        int id PK
        string tracker_id FK
        datetime time "utc, tz-aware"
        float lat "nullable"
        float lng "nullable"
        float speed
        bool shock
        float accel "m/s2"
        float pitch
        float roll
        float temp "nullable"
        float pressure "nullable"
        int boot_count
    }

    TRACKER_DIAGNOSTICS {
        string tracker_id PK "FK"
        int bmp
        int mpu
        int gps
        int spiffs
        datetime updated_at
    }

    ALERT_SETTINGS {
        string tracker_id PK "FK"
        bool enabled
        float temp_max
        float temp_min "nullable"
        int max_shocks
        float shock_threshold "m/s2"
    }
```

Ключові властивості:

- `UNIQUE (tracker_id, time)` у `records` — ідемпотентність і одночасний індекс для «останні N».
- `ON DELETE CASCADE` від `trackers` до `records`, `diagnostics`, `alert_settings`.
- `ON DELETE SET NULL` від `users` до `trackers.owner_id` (при видаленні юзера трекер залишається без прив'язки).
- `alert_settings` видаляється `delete-orphan` разом з `unbind`.

---

## 4. Frontend Architecture

### 4.1 Поточна структура (static SPA, no build)

```mermaid
flowchart TB
    subgraph pages["Pages (frontend/*.html)"]
        login["login.html"]
        dash["dashboard.html"]
        tele["telemetry.html"]
        diag["diagnostics.html"]
        index["index.html → login"]
    end

    subgraph shared["Shared modules"]
        i18n["i18n.js<br/>translations, applyTranslations()"]
        api["api.js<br/>SptApi, AuthStore,<br/>ApiError, request()"]
        appjs["app.js<br/>parcelsCache, recordsCache,<br/>drawRoute, DIAG_INFO, state helper"]
        css["style.css<br/>theme + layout"]
    end

    subgraph external["3rd party"]
        leaflet["Leaflet (map)"]
        charts["Chart/graph rendering"]
    end

    subgraph backend["Backend"]
        rest["REST + JWT"]
    end

    login --> api
    dash --> api
    tele --> api
    diag --> api
    dash --> appjs
    tele --> appjs
    diag --> appjs
    appjs --> api
    api --> rest
    dash --> leaflet
    tele --> charts
    api -.-> i18n
```

### 4.2 Відповідальність модулів

| Модуль | Відповідальність | Нотатки |
|---|---|---|
| `api.js` | REST-клієнт, JWT, локалізація помилок | `SPT_API_URL` або same-origin relative |
| `app.js` | Кеш посилок/записів, рендер маршруту, стани «online/offline» | short-cache 2 с проти дублюючих запитів |
| `i18n.js` | Переклади, `t()`, `applyTranslations()` | data-i18n-* атрибути |
| `style.css` | Єдина тема | без CSS-фреймворку |
| Pages | Тільки UI + bootstrap скрипти | `requireLogin()` на захищених сторінках |

### 4.3 Цільова (target) фронтенд-структура

```mermaid
flowchart LR
    ui["UI Components<br/>ParcelList, MapView,<br/>TelemetryChart, DiagnosticsPanel"]
    store["Store<br/>(state, actions, cache,<br/>TTL + invalidation)"]
    svc["API Services<br/>Auth, Parcel, Admin,<br/>Telemetry"]
    ws["WebSocket Client<br/>subscribe / reconnect / ack"]
    ui --> store
    store --> svc
    svc --> ws
    svc -->|"REST + JWT"| api[("Backend API")]
    ws -->|"WSS"| api
```

---

## 5. Архітектурні примітки

- **Уникнення N+1**: `/admin/overview` віддає всі трекери одним запитом (frontend не робить цикл по трекерам).
- **Безпека фронту**: JWT у `localStorage`; істотний розподіл ролей робиться на бекенді.
- **Час**: уся телеметрія зберігається в UTC, фронт показує в UTC або конвертує локально.
- **Масштабування v1**: FastAPI async + пул PostgreSQL достатні для ~десятків пристроїв із 1-хв інтервалом.