# Тестування — Smart Parcel Tracker

Огляд усіх рівнів тестування проєкту: що покрито, як запускати, що додати далі.

```
                    ┌───────────────────────────┐
   e2e/             │  End-to-End (docker композ │
   device_simulator │  + симулятор ESP32)        │
                    └─────────────┬─────────────┘
                                  ▼
   backend/tests/    ┌───────────────────────────┐
   integration/      │  Integration (pytest +     │
                     │  реальна PostgreSQL)      │
                     └─────────────┬─────────────┘
                                  ▼
   backend/tests/    ┌───────────────────────────┐
   unit/             │  Unit (pytest, без БД)    │
                     └───────────────────────────┘

   SmartParcel/test/ ┌───────────────────────────┐
                     │  Host unit (Unity + gcc)  │
                     └───────────────────────────┘

   HITL checklist    ┌───────────────────────────┐
                     │  Ручні тести на платі      │
                     └───────────────────────────┘
```

## Що вже є

| Рівень | Де | Інструмент | Поточний стан |
|---|---|---|---|
| Backend unit | `backend/tests/unit/` | pytest, pydantic, argon2, PyJWT | ✅ 57 тестів |
| Backend integration | `backend/tests/integration/` | pytest + httpx ASGI + PostgreSQL + Alembic | ✅ 34 тести |
| Firmware host unit | `SmartParcel/test/` | Unity + gcc (чиста логіка без ESP-IDF) | ✅ 37 тестів |
| Firmware HITL | `docs/testing/firmware-hitl-checklist.md` | ручні, на реальній платі | 📋 чек-лист |
| End-to-end | `e2e/` | docker-compose + Python-симулятор пристрою | 🧪 скрипт + інструкція |

**Разом: 128 автоматизованих тестів** (57 + 34 + 37).

---

## 1. Backend-тести

```powershell
# Вимоги: PostgreSQL доступний і роль може створювати БД
# (default: postgresql+asyncpg://spt:spt@localhost:5432/spt_test)
cd C:\Users\Admin\Desktop\SmartParcel\backend

pip install -r requirements-dev.txt

# лише unit (БД не потрібна)
python -m pytest tests/unit -q

# усе разом (integration створить spt_test і накатить міграції)
python -m pytest tests -q

# з покриттям
python -m pytest tests -q --cov=app --cov-report=term-missing
```

Якщо PostgreSQL має інші реквізити:

```powershell
$env:TEST_DATABASE_URL = "postgresql+asyncpg://user:pass@localhost:5432/spt_test"
$env:TEST_DB_ADMIN_URL = "postgresql+asyncpg://user:pass@localhost:5432/spt"   # для CREATE DATABASE
python -m pytest tests -q
```

### Що покривається

| Файл | Що перевіряє |
|---|---|
| `unit/test_schemas.py` | валідація `RecordIn`/`DeviceIngest`: майбутній час, діапазони lat/lng/speed/accel/pressure, 1..100 записів |
| `unit/test_security.py` | sha256-хеш device-token, `safe_equal`, Argon2 roundtrip + різний salt, JWT roundtrip, exp/garbage |
| `integration/test_device_claim.py` | 201 + хеш у БД (не сам токен), 401 на поганий PIN, 404 на неіснуючий трекер, 422 на відсутні полями/заголовки, ре-cl claim інвалідовує старий токен |
| `integration/test_device_ingest.py` | батч із 20 → `accepted:20`; **ідемпотентність** — той самий батч → `{"accepted":0,"duplicates":20}` (`ON CONFLICT DO NOTHING`); часткові дублікати; 401/422 на битий JSON; `diagnostics` оновлює трекер |
| `integration/test_parcels_api.py` | `limit` + порядок `ORDER BY time`, чужі записи → 404, bind/unbind, diagnostics, `run_test`, `simulate` → 403 коли вимкнено |

### Знайдені баги (які тести зловили)

1. **`opentelemetry-api` vs FastAPI 0.165** — `get_logger()` signature → `TypeError` на *кожному* запиті. Виправлено піном `opentelemetry-api==1.26.0` у `backend/requirements.txt`.
2. **`/auth/admin` прибрано + `ensure_admin` понижує адміна до клієнта** — адміна не можна створити через API, отже `/admin/*` непридатний. Тести створюють адміна напряму в БД; потребує рішення (або повернути ендпоінт, або адмін-скрипт).
3. **`InMemoryRateLimiter` не фіксує стан між воркерами** — додано `reset()`; для продакшену потрібен Redis.

---

## 2. Firmware host-тести

```bash
# Ubuntu/WSL: потрібен лише gcc
cd /mnt/c/Users/Admin/Desktop/SmartParcel/SmartParcel
bash test/run_tests.sh
```

або в PowerShell (якщо є gcc у PATH):

```powershell
.\SmartParcel\test\run_tests.ps1
```

### Що покривається

| Файл | Модуль | Тести |
|---|---|---|
| `test_nmea.c` | `main/nmea.c` | контрольні суми (ок/бита/не-hex), RMC (фікс, статус V, дата/час, вузли→км/год), GGA (quality 0 vs 1), S/W → від'ємні координати, вихід за ±90/±180, overflow буфера, формат UTC (включно з регресією на маскування 2094), потокова подача символів |
| `test_bmp280.c` | `main/bmp280.c` | розпаковка калібровки, еталонні значення, монотонність температури/тиску, `adc_T=0x80000` → false, `dig_P1=0` → false, NULL-safety |
| `test_imu.c` | `main/imu.c` | сире→м/с², g в стані спокою = 1.0 g, довільний вектор (3,4,0)→5 g, поріг удару (включно) |
| `test_telemetry.c` | `main/telemetry.c` | повний JSON, `null` для невалідних сенсорів, відсутність `time` без фіксу, `shock` + м/с², форма об'єкта |

### Архітектурна зміна задля тестованості

Чиста логіка винесена з `sensors.c` у окремі модулі без залежностей від ESP-IDF:

| Модуль | Що містить |
|---|---|
| `main/nmea.c/.h` | NMEA-парсер (RMC/GGA) + формат UTC |
| `main/bmp280.c/.h` | калібровка та компенсація BMP280 |
| `main/imu.c/.h` | сире→м/с², g-force, детекція удару |

`sensors.c` лишається HAL-шаром: I2C/UART + виклики цих модулів. Константи MPU (`IMU_LSB_PER_G`, `IMU_GRAVITY`) переїхали в `imu.h`, `config.h` зберігає аліаси.

---

## 3. Firmware HITL (на платі)

Див. [`firmware-hitl-checklist.md`](./firmware-hitl-checklist.md): тести офлайн-буфера SPIFFS та відмови датчиків.

---

## 4. End-to-End

Див. [`../e2e/README.md`](../../e2e/README.md): піднімає backend + БД через Docker Compose і прогоняє Python-симулятор пристрою (claim → маршрут по Львову → удар → перевірка через API).

```powershell
cd C:\Users\Admin\Desktop\SmartParcel
docker compose -f backend\docker-compose.yml up --build -d
pip install -r e2e\requirements.txt     # немає зовнішніх залежностей, але красиво
python e2e\device_simulator.py --tracker PARCEL-001 --pin 1234
```

---

## 5. CI (що варто додати)

| Джоб | Що робить |
|---|---|
| `backend` | Postgres service + `pytest -q --cov=app` |
| `frontend` | Vitest + один Playwright smoke |
| `firmware` | `idf.py set-target esp32 && idf.py build` + `bash test/run_tests.sh` |

Формат — `.github/workflows/ci.yml`, див. приклад у звіті/завданні курсу.

---

## 6. Що додати далі

1. **Frontend unit** (Vitest + jsdom): `api.js` — мапінг помилок, `AuthStore`, `app.js` — `escapeHtml`, `getDeviceState`.
2. **Frontend E2E** (Playwright): login → список посилок → телеметрія.
3. **Одноразовий CI** із трьoma джобами.
4. **Навантаження**: кілька симуляторів одночасно → перевірити `bulk_insert` та `on_conflict`.
5. **Security**: перевірка, що `device_token` ніде не повертається двічі, що `X-Device-Token` не потрапляє в логи.