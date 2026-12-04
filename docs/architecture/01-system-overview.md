# 01 — Загальна архітектура системи (C4 Container Diagram)

> Smart Parcel Tracker — IoT-платформа для моніторингу посилок у логістичній ланцюжку.
> Документ описує архітектуру на рівні **контейнерів** (C4 Model, level 2).

---

## 1. Діаграма контейнерів

> **Прим.:** Mermaid на GitHub/GitLab не підтримує нативний `C4Container`. Тому діаграма
> реалізована стилізованим `flowchart TD` із тією ж семантикою C4: кожен вузол — окремий
> контейнер, кожна стрілка підписана протоколом і форматом даних.

```mermaid
flowchart TD
    subgraph clients["User Devices (Actors)"]
        client["Client Browser<br/>клієнт / власник посилки"]
        admin["Admin Browser<br/>адміністратор системи"]
    end

    subgraph edge["Delivery Edge"]
        ngrok["ngrok tunnel<br/>HTTPS reverse proxy<br/>(опційно, для публікації)"]
    end

    subgraph webtier["Web Tier"]
        frontend["Static Frontend<br/>HTML / CSS / Vanilla JS<br/>Leaflet maps, i18n"]
    end

    subgraph apptier["Application Tier"]
        api["Backend API<br/>FastAPI + uvicorn<br/>REST / JSON / JWT"]
    end

    subgraph datatier["Data Tier"]
        pg["PostgreSQL<br/>users, trackers, records,<br/>tracker_diagnostics, alert_settings"]
    end

    subgraph iot["IoT Tier"]
        esp32["ESP32 Device<br/>ESP-IDF 6.1.1 (pure C)<br/>app_main / main loop"]
        bmp["BMP280<br/>Temperature / Pressure"]
        mpu["MPU6050<br/>Accel / Gyro (IMU)"]
        gps["NEO-6M GPS<br/>NMEA over UART"]
        wake["Wake button / reed<br/>GPIO33"]
    end

    %% protocols / data formats
    client -->|"HTTPS / HTML+JS<br/>(Browser)"| frontend
    admin -->|"HTTPS / HTML+JS<br/>(Browser)"| frontend
    frontend -->|"HTTPS REST / JSON<br/>Authorization: Bearer JWT"| api
    api -->|"SQL over TCP<br/>asyncpg, one tx per request"| pg
    esp32 -->|"HTTPS REST / JSON<br/>X-Tracker-Id, X-Device-Token"| api
    ngrok -.->|"HTTPS passthrough"| api
    esp32 --> bmp
    esp32 --> mpu
    esp32 --> gps
    esp32 --> wake
    esp32 -.->|"I2C bus 0 / bus 1"| bmp
    esp32 -.->|"I2C bus 1"| mpu
    esp32 -.->|"UART2 NMEA 9600"| gps
    esp32 -.->|"GPIO / EXT0"| wake

    classDef actor fill:#d5e8d4,stroke:#82b366,color:#000
    classDef container fill:#dae8fc,stroke:#6c8ebf,color:#000
    classDef database fill:#e1d5e7,stroke:#9673a6,color:#000
    class client,admin actor
    class frontend,api,esp32,bmp,mpu,gps,wake,ngrok container
    class pg database
```

---

## 2. Опис контейнерів

| Контейнер | Технологія | Відповідальність | Runtime |
|---|---|---|---|
| **Client Browser** | Chrome/Firefox, multi-page static UI | Перегляд посилок, телеметрії, діагностики, прив'язка трекерів | Cloud / LAN |
| **Admin Browser** | — | Реєстр трекерів, `overview`, ротація device-token | Cloud / LAN |
| **Static Frontend** | HTML/CSS/JS (no build), Leaflet | UI, JWT-сесія, REST-клієнт, графіки, i18n | nginx / FastAPI static mount |
| **Backend API** | FastAPI, uvicorn, SQLAlchemy 2.0 async | Auth, ingest телеметрії, provisioning, права доступу | Docker / venv |
| **PostgreSQL** | PostgreSQL 15+ | Єдине джерело правди | Docker / managed |
| **ngrok tunnel** | ngrok | Публікація локального API назовні | host |
| **ESP32 Device** | ESP-IDF 6.1.1, C | Збір сенсорів, offline-буфер, TLS-відправка | device |
| **BMP280 / MPU6050** | I2C | Температура, тиск, акселерометр/гіроскоп | device |
| **NEO-6M GPS** | UART NMEA | Координати, швидкість, UTC-час | device |
| **Wake button** | GPIO + EXT0 | Ручне пробудження / deep-sleep trigger | device |

---

## 3. Потоки даних (Data Flow)

### 3.1 Provisioning (перший запуск пристрою)

```text
Boot → NVS::load → Wi-Fi connect (NVS/Fallback SSID) → POST /device/claim
     → token stored in NVS → вхід у робочий цикл
```

- Пристрій перевіряє наявність `tracker_id` + 4-значного `pin`.
- Якщо `device_token` відсутній — він викликає `POST /device/claim`.
- Backend зберігає лише SHA-256 токена; сирий токен повертається один раз.

### 3.2 Робочий цикл (поточна реалізація)

```text
sensors_init → STARTUP_LISTEN_MS → print_startup_report
  loop:
      handle_serial_provisioning()      // STATUS / PROVISION / CLEAR ...
      sensors_update()                  // GPS-парсинг, g-peaks (~100 Гц)
      if SEND_INTERVAL_MS elapsed:
          sensors_sample() → telemetry_to_json()
          storage_append(JSONL)         // black-box у SPIFFS
          sync_network():
              Wi-Fi connect → claim (if no token) → NTP
              POST /device/records (batch up to 20)
              якщо accepted == sent → storage_clear()
          [опційно] power_sleep()       // ENABLE_DEEP_SLEEP=0 за замовчуванням
```

### 3.3 Offline-first модель

1. Кожен запис **спершу** потрапляє у SPIFFS (`/telemetry.jsonl`).
2. Відправка йде batch-ом як JSON-масив.
3. Ідемпотентність гарантована БД: `UNIQUE(tracker_id, time)`.
4. Помилкова/корисна відправка → лог не чиститься, повтори на наступному циклі.
5. FIFO-cleanup при переповненні (`LOG_MAX_BYTES`, `FS_MIN_FREE_BYTES`).

### 3.4 Frontend

- Frontend читає дані через `GET /parcels`, `GET /parcels/{id}/records`.
- Рекомендований polling: 5–15 с (зараз без WebSocket).
- Див. [`02`](./02-web-app-architecture.md) для цільової realtime-моделі.

---

## 4. Цільова (target) архітектура realtime

Поточна реалізація використовує pull-модель: прошивка пушить раз на `SEND_INTERVAL_MS`,
браузер опитує REST. Для продакшен-масштабу рекомендовано:

```mermaid
flowchart LR
    esp32["ESP32<br/>Device"] -->|"MQTT over TLS<br/>topic: devices/{id}/telemetry"| broker["MQTT Broker<br/>(Mosquitto / EMQX / AWS IoT)"]
    broker -->|"subscribe<br/>TelemetryWorker"| api["Backend API"]
    api -->|"WebSocket<br/>telemetry.updated"| fe["Frontend"]
    fe -->|"REST / WS"| api
    api --> pg[("PostgreSQL")]
```

Повна оцінка та план міграції — у roadmap документа.

---

## 5. Архітектурні рішення (ADR summary)

| ID | Рішення | Обґрунтування | Статус |
|---|---|---|---|
| ADR-01 | Pure C + ESP-IDF, без Arduino core | Повний контроль над задачами/LwIP/TLS, менше пам'яті | Accepted |
| ADR-02 | HTTPS REST замість MQTT для v1 | Менше інфраструктури; ngrok для PoC | Accepted (v1) |
| ADR-03 | SPIFFS JSONL black-box | Дешевий офлайн-буфер без літ. сховища | Accepted |
| ADR-04 | `UNIQUE(tracker_id, time)` для idempotency | Прошивка може повторити batch | Accepted |
| ADR-05 | Device token = SHA-256 у БД | Витік БД не компрометує пристрій | Accepted |
| ADR-06 | Frontend без SPA-framework | Проєкт навчальний/PoC, швидший старт | Accepted |
| ADR-07 | MQTT + WebSocket у v2 | Realtime, масштаб, зменшення polling | Proposed |
| ADR-08 | OTA через `esp_https_ota` | Полеве оновлення прошивки | Proposed |
| ADR-09 | Command queue для actuator/relay | Потрібен downlink на пристрій | Proposed |