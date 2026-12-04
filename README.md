# Smart Parcel Tracker

IoT-система відстеження посилок: трекер на **ESP32** збирає телеметрію з датчиків,
зберігає її локально та надсилає на **FastAPI**-бекенд із **PostgreSQL**;
користувач працює з **браузерним інтерфейсом** (карта, графіки, діагностика).

```
┌───────────────┐   HTTPS REST/JSON    ┌────────────────┐
│  ESP32 трекер │ ───────────────────► │  FastAPI API   │
│  SmartParcel/ │   X-Tracker-Id       │  backend/      │
│  (ESP-IDF C)  │   X-Device-Token     │                │
└──────┬────────┘                      └───────┬────────┘
       │ I2C / UART / GPIO                     │ SQL (asyncpg)
       ▼                                       ▼
  BMP280 / MPU6050 / GPS                ┌────────────────┐
                                        │  PostgreSQL    │
                                        └────────────────┘
┌───────────────┐   HTTPS + JWT        │
│  Frontend     │ ─────────────────────┘
│  (static SPA) │
└───────────────┘
```

---

## 1. Склад репозиторію

| Папка | Що це | Стек |
|---|---|---|
| [`SmartParcel`](./SmartParcel) | Прошивка трекера | ESP-IDF 6.1.1, чистий C, FreeRTOS |
| [`backend`](./backend) | REST API, БД, бізнес-логіка | FastAPI, SQLAlchemy 2.0 async, Alembic, PostgreSQL |
| [`frontend`](./frontend) | Вебінтерфейс | HTML/CSS/Vanilla JS, Leaflet, без build-step |
| [`docs`](./docs) | Архітектурна документація,тести + діаграми | Mermaid |
| [`docs/architecture`](./docs/architecture) | C4 / UML / ERD / Sequence | Markdown + Mermaid |
| [`docs/testing`](./docs/testing) | тест кейси| Markdown + Mermaid |
| [`docs/e2e`](./docs/e2e) | тестування | pytest + httpx |


---

## 2. Швидкий старт

### 2.1 Прошивка (ESP32)

```powershell
cd C:\Users\Admin\Desktop\SmartParcel\SmartParcel
C:\Espressif\tools\Microsoft.v6.1.1.PowerShell_profile.ps1   # активація IDF
idf.py set-target esp32
idf.py build
idf.py -p COM15 flash monitor        # COM15 = USB-SERIAL CH340
```

У Espressif IDE: **File → Import → Existing IDF Project** → вибрати папку `SmartParcel`
(не `main`) → `Project → Build Project`.

Докладно: [`SmartParcel/README.md`](./SmartParcel/README.md).

### 2.2 Бекенд

```powershell
cd C:\Users\Admin\Desktop\SmartParcel\backend
docker compose up --build            # Postgres + міграції + API на :8000
```

Або без Docker:

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install -r requirements.txt
copy .env.example .env                # задати JWT_SECRET, ADMIN_PASSWORD
alembic upgrade head
uvicorn app.main:app --reload
```

Перевірка: `curl.exe -sS http://localhost:8000/health` → `{"status":"ok"}`.

### 2.3 Фронтенд

Папка `frontend` — звичайний static site. Працює двома способами:

1. **Через бекенд** (рекомендовано): FastAPI сам монтує `frontend/` як static files —
   відкриваєте `http://localhost:8000/login.html`.
2. **Окремий сервер для розробки:**
   ```powershell
   cd C:\Users\Admin\Desktop\SmartParcel\frontend
   npx serve .          # або: Live Server у VS Code
   ```
   Тоді в `frontend/api.js` задайте `window.SPT_API_URL = "http://localhost:8000"`.

---

## 3. Протокол пристрою

### 3.1 Provisioning (перший запуск)

| Крок | Дія |
|---|---|
| 1 | Пристрій читає `tracker_id` + `pin` із NVS (fallback — `main/config.h`) |
| 2 | Підключається до Wi-Fi (NVS → друга мережа з `config.h` → скан) |
| 3 | Якщо токена немає: `POST /device/claim` → токен зберігається в NVS |
| 4 | Далі робочий цикл: `POST /device/records` кожні `SEND_INTERVAL_MS` |

### 3.2 Формат телеметрії

```json
{
  "records": [
    {
      "boot_count": 1,
      "time": "2026-12-03T18:09:00Z",
      "temp": 29.54,
      "pressure": 994.06,
      "shock": false,
      "accel": 10.15,
      "pitch": -0.0,
      "roll": 4.5,
      "lat": 49.825131,
      "lng": 24.011459,
      "speed": 0.1
    }
  ],
  "diagnostics": {"bmp": 0, "mpu": 0, "gps": 0, "spiffs": 0}
}
```

> Ідемпотентність: `UNIQUE(tracker_id, time)` — повторна відправка того ж пакета
> поверне `{"accepted":0,"duplicates":1}`.

### 3.3 Offline-first

Кожен запис спершу потрапляє у SPIFFS (`/telemetry.jsonl`), потім відправляється
batch-ом (до 20 записів). При помилці/офлайні лог не чиститься — повтори на
наступному циклі. При переповненні — FIFO-cleanup (`FIFO_DROP_PERCENT`).

---

## 4. REST API (основне)

| Метод і шлях | Хто | Опис |
|---|---|---|
| `POST /auth/register`, `/auth/login` | всі | вхід/реєстрація |
| `POST /auth/admin` | адмін | вхід адміністратора |
| `GET /parcels` | клієнт/адмін | мої/усі посилки |
| `POST /parcels` | клієнт | прив’язка трекера `{tracker_id, pin, name}` |
| `GET /parcels/{id}/records` | власник/адмін | телеметрія |
| `GET /parcels/{id}/diagnostics` | власник/адмін | діагностика модулів |
| `POST /parcels/{id}/test` | власник/адмін | `ping` / `sensors` / `simulate` |
| `GET/PUT /parcels/{id}/alerts` | власник/адмін | налаштування тривог |
| `POST /admin/trackers` | адмін | реєстр трекерів |
| `POST /admin/trackers/{id}/unbind` | адмін | примусово відв’язати |
| `POST /admin/trackers/{id}/device-token` | адмін | новий токен |
| `GET /admin/overview` | адмін | моніторинг одним запитом |
| `POST /device/claim` | пристрій | отримати токен за PIN |
| `POST /device/records` | пристрій | прийом телеметрії |

Деталі схеми БД та всі моделі — у [`docs/architecture/02-web-app-architecture.md`](./docs/architecture/02-web-app-architecture.md).

---

## 5. Конфігурація

### Прошивка — `SmartParcel/main/config.h`

| Параметр | Призначення |
|---|---|
| `SERVER_URL` | адреса бекенду (LAN IP або ngrok) |
| `NTP_SERVER` | сервер часу |
| `PIN_I2C1_*`, `PIN_I2C2_*` | BMP280 / MPU6050 |
| `PIN_GPS_RX/TX` | UART GPS |
| `PIN_WAKEUP` | кнопка/геркон пробудження |
| `SEND_INTERVAL_MS` | інтервал відправки |
| `SLEEP_INTERVAL_S`, `ENABLE_DEEP_SLEEP` | deep sleep (0 = вимкнено) |
| `WIFI_SSID*`, `WIFI_PASS*` | резервні мережі (NVS має пріоритет) |
| `TRACKER_ID`, `TRACKER_PIN` | fallback provisioning |
| `LOG_MAX_BYTES`, `FIFO_DROP_PERCENT` | політика SPIFFS |

### Бекенд — `backend/.env`

| Ключ | Призначення |
|---|---|
| `DATABASE_URL` | `postgresql+asyncpg://…` |
| `JWT_SECRET` | секрет підпису токенів |
| `ACCESS_TOKEN_TTL_MINUTES` | час життя JWT |
| `CORS_ORIGINS` | дозволені origin для фронтенду |
| `ADMIN_LOGIN`, `ADMIN_PASSWORD` | перший адмін |
| `ENABLE_SIMULATION` | дозвіл на «симулювати удар» |

> **`.env` у git не потрапляє** — він у `.gitignore`. На іншому ПК створіть його з `.env.example`.

---

## 6. Апаратна частина

| Модуль | Інтерфейс | Піни |
|---|---|---|
| ESP32 DEVKIT V1 | — | target `esp32` |
| BMP280 | I2C bus 0 | GPIO21 (SDA), GPIO22 (SCL) |
| MPU6050 | I2C bus 1 | GPIO18 (SDA), GPIO19 (SCL) |
| NEO-6M GPS | UART | GPIO16 (RX), GPIO17 (TX) |
| Кнопка/геркон | GPIO + EXT0 | GPIO33 |
| SPIFFS / RTC | flash / RTC RAM | журнал + `boot_count` |

Коди діагностики: `0` OK, `101/102` BMP280, `201/202` MPU6050,
`301` GPS без фіксу, `302` GPS UART offline, `401` SPIFFS mount, `402` SPIFFS full.

---

## 7. Архітектурна документація

| Документ | Що всередині |
|---|---|
| [`docs/architecture/01-system-overview.md`](./docs/architecture/01-system-overview.md) | C4-діаграма контейнерів, протоколи, потоки даних, ADR |
| [`docs/architecture/02-web-app-architecture.md`](./docs/architecture/02-web-app-architecture.md) | Backend components, UML-класи, ERD, Frontend architecture |
| [`docs/architecture/03-esp32-firmware.md`](./docs/architecture/03-esp32-firmware.md) | Layered-архітектура, UML State Machine, модульна діаграма |
| [`docs/architecture/04-sequence-flows.md`](./docs/architecture/04-sequence-flows.md) | Sequence-діаграми 3 критичних сценаріїв |

Готові діаграми у `docs/*.drawio` та зображення в `docs/img/` (використовувались у звіті).

---

## 7a. Тестування

Повна документація зі запуском тестів: [`docs/testing/README.md`](./docs/testing/README.md).

| Рівень | Де | Команда | Тестів |
|---|---|---|---|
| Backend unit (без БД) | `backend/tests/unit/` | `cd backend; python -m pytest tests/unit -q` | 57 |
| Backend integration (PostgreSQL) | `backend/tests/integration/` | `cd backend; python -m pytest tests -q` | 34 |
| Firmware host unit | `SmartParcel/test/` | `bash SmartParcel/test/run_tests.sh` | 37 |
| Firmware HITL (на платі) | `docs/testing/firmware-hitl-checklist.md` | ручний чек-лист | — |
| End-to-end | `e2e/` | `python e2e\device_simulator.py --bind` | сценарій |

Перш ніж запустити backend-тести:

```powershell
cd backend
pip install -r requirements-dev.txt   # pytest, pytest-asyncio, httpx, pytest-cov
```

Integration-тести створять тестову БД `spt_test` і накатять Alembic-міграції самі.
Якщо PostgreSQL має інші реквізити доступу — задайте змінні:

```powershell
$env:TEST_DATABASE_URL = "postgresql+asyncpg://user:pass@localhost:5432/spt_test"
$env:TEST_DB_ADMIN_URL = "postgresql+asyncpg://user:pass@localhost:5432/spt"
```

---

## 8. Типові проблеми

| Симптом | Причина / рішення |
|---|---|
| `POST /device/records -> 400` | ngrok-тунель офлайн: `curl.exe -sS https://YOUR-URL/health`, перезапустіть `ngrok http 8000`, оновіть `SERVER_URL` |
| `Invalid username or token` / `403` | GitHub: потрібен PAT зі scope `repo`, не пароль |
| IDE не бачить COM-порт | кабель «тільки заряджання» / драйвер CH340 / див. Device Manager → Ports |
| `Wrong boot mode detected (0x13)` | тримайте **BOOT**, натисніть **EN**, відпустіть EN, потім BOOT; флешіть з `--before no-reset` |
| `esp_sleep_enable_ext0_wakeup` not declared | target IDE не `esp32`; `idf.py set-target esp32` |
| `Static assertion failed: RTC_DATA_ATTR` | target IDE не `esp32` (наприклад `esp32c2`) |
| Дані не видно у фронтенді | перевірте `/health`, `.env` (CORS), прив’язку трекера через `POST /parcels` |
| Frontend відкритий окремо → Network Error | задайте `window.SPT_API_URL` у `frontend/api.js` |

---

## 9. Git

```powershell
git init -b main
git add -A
git commit -m "Smart Parcel Tracker: firmware, backend, frontend, docs"
git remote add origin https://github.com/<ваш-логін>/SmartParcel.git
git push -u origin main
```

Що **не** потрапляє в репозиторій (див. `.gitignore`): `SmartParcel/build/` (~175 МБ),
`backend/.venv/` (~57 МБ), `backend/.env`, `__pycache__`, `.idea`, `.vscode`,
`.project/.cproject`, `node_modules`.

---

## 10. Технології

| Компонент | Технології |
|---|---|
| Прошивка | ESP-IDF 6.1.1, C, FreeRTOS, `esp_wifi`, `esp_http_client`, `esp_netif_sntp`, SPIFFS, NVS, I2C/UART drivers |
| Бекенд | Python, FastAPI, Pydantic v2, SQLAlchemy 2.0 async, asyncpg, Alembic, Argon2, PyJWT |
| БД | PostgreSQL 15+ |
| Фронтенд | HTML5, CSS3, Vanilla JS, Leaflet, Web Storage API |
| Інфра | Docker Compose, ngrok (публікація API), GitHub Actions (планується) |
