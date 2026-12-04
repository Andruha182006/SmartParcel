# SmartParcel

**SmartParcel** — це IoT-система для відстеження посилок. Прошивка на ESP32 збирає температуру, тиск, прискорення, дані про удар і координати GPS, зберігає телеметрію офлайн і передає її на FastAPI-бекенд. Дані відображаються у веб-інтерфейсі на карті та графіках.

```mermaid
flowchart LR
    Device[ESP32 трекер<br/>C / ESP-IDF]
    API[FastAPI backend<br/>Python]
    DB[(PostgreSQL)]
    Web[Веб-інтерфейс<br/>HTML / CSS / JavaScript]

    Device -->|HTTP/JSON<br/>Tracker ID + Device Token| API
    Device -->|I2C / UART / GPIO| Sensors[BMP280 / MPU6050 / GPS]
    API -->|asyncpg| DB
    Web -->|JWT + REST API| API
```

## Можливості

- 📍 Моніторинг координат, швидкості та стану трекера
- 🌡️ Збір температури і атмосферного тиску
- 💥 Реєстрація ударів і збурень руху
- 📴 Автономне збереження телеметрії у SPIFFS та повторна відправка
- 🔐 Реєстрація пристроїв через PIN та робота з токеном пристрою
- 👤 Розділення ролей користувача й адміністратора
- 🗺️ Карта маршруту, графіки телеметрії та діагностика датчиків
- ⚙️ Налаштування порогів тривог і ручні тестові дії

## Структура проєкту

| Компонент | Опис | Технології |
|---|---|---|
| [`SmartParcel/`](./SmartParcel) | Прошивка ESP32 та апаратні налаштування | C, ESP-IDF, FreeRTOS |
| [`backend/`](./backend) | REST API, авторизація, база даних та міграції | Python, FastAPI, SQLAlchemy, PostgreSQL |
| [`frontend/`](./frontend) | Клієнтська панель користувача та адміністратора | HTML, CSS, JavaScript |
| [`docs/`](./docs) | Архітектура, схеми та тестова документація | Markdown, Mermaid, Draw.io |
| [`e2e/`](./e2e) | Засоби і сценарії сквозного тестування | Python, pytest, httpx |

## Швидкий старт

Потрібні:

- [ESP-IDF 6.1.1](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/get-started/) для прошивки
- Python 3.11+
- Docker та Docker Compose
- Сучасний браузер

### 1. Запуск бекенду

```bash
cd backend
cp .env.example .env
# Заповніть JWT_SECRET, ADMIN_LOGIN і ADMIN_PASSWORD у файлі .env

docker compose up --build
```

API буде доступне за адресою:

- API: `http://localhost:8000`
- Swagger: `http://localhost:8000/docs`
- Перевірка стану: `http://localhost:8000/health`

Також можна запустити бекенд локально:

```bash
cd backend
python -m venv .venv
source .venv/bin/activate        # Linux/macOS
# .venv\Scripts\Activate.ps1     # Windows PowerShell

pip install -r requirements.txt
alembic upgrade head
uvicorn app.main:app --reload
```

### 2. Відкриття веб-інтерфейсу

Через FastAPI:

```text
http://localhost:8000/login.html
```

Для окремого сервера розробки:

```bash
cd frontend
npx serve .
```

Якщо фронтенд і API знаходяться на різних адресах, задайте URL у [`frontend/api.js`](./frontend/api.js):

```javascript
window.SPT_API_URL = "http://localhost:8000";
```

### 3. Збірка й прошивка ESP32

```bash
cd SmartParcel
idf.py set-target esp32
idf.py build
idf.py -p COM5 flash monitor
```

Замініть `COM5` на потрібний послідовний порт у Windows або `/dev/ttyUSB0` у Linux.

Налаштування пінів, мереж і інтервалу відправки знаходяться у [`SmartParcel/main/config.h`](./SmartParcel/main/config.h). Детальна інструкція — у [`SmartParcel/README.md`](./SmartParcel/README.md).

## Реєстрація пристрою

Типовий цикл роботи трекера:

1. Прошивка отримує номер трекера та PIN із NVS або резервної конфігурації.
2. ESP32 підключається до Wi-Fi.
3. Пристрій викликає `POST /device/claim` і отримує токен.
4. Токен зберігається у NVS.
5. Телеметрія пакетами надсилається у `POST /device/records`.

При втраті мережі записи спочатку додаються до журналу `telemetry.jsonl` у SPIFFS. Коли мережа повертається, накопичені записи повторно надсилаються пакетами.

## Основні ендпоінти

| Метод | Шлях | Призначення |
|---|---|---|
| `POST` | `/auth/register` | Реєстрація користувача |
| `POST` | `/auth/login` | Вхід користувача |
| `POST` | `/auth/admin` | Вхід адміністратора |
| `GET` | `/parcels` | Список посилок |
| `POST` | `/parcels` | Прив’язка посилки до трекера |
| `GET` | `/parcels/{id}/records` | Історія телеметрії |
| `GET` | `/parcels/{id}/diagnostics` | Діагностика датчиків |
| `PUT` | `/parcels/{id}/alerts` | Налаштування тривог |
| `POST` | `/device/claim` | Отримання токена пристроєм |
| `POST` | `/device/records` | Завантаження телеметрії |
| `GET` | `/admin/overview` | Загальний стан системи для адміністратора |

Повний список і схеми запитів доступні у Swagger: `http://localhost:8000/docs`.

## Формат телеметрії

```json
{
  "records": [
    {
      "boot_count": 1,
      "time": "2026-12-04T12:00:00Z",
      "temp": 22.5,
      "pressure": 1013.2,
      "shock": false,
      "accel": 9.8,
      "pitch": 1.2,
      "roll": 0.4,
      "lat": 50.4501,
      "lng": 30.5234,
      "speed": 0.0
    }
  ],
  "diagnostics": {
    "bmp": 0,
    "mpu": 0,
    "gps": 0,
    "spiffs": 0
  }
}
```

Повторно надісланий запис із тим самим трекером і часом не створює дублікат завдяки унікальному індексу в базі даних.

## Апаратна конфігурація

| Модуль | Інтерфейс | Типові піни ESP32 |
|---|---|---|
| ESP32 DEVKIT V1 | — | Target `esp32` |
| BMP280 | I2C | SDA `GPIO21`, SCL `GPIO22` |
| MPU6050 | I2C | SDA `GPIO18`, SCL `GPIO19` |
| NEO-6M GPS | UART | RX `GPIO16`, TX `GPIO17` |
| Кнопка / геркон | GPIO / EXT0 | `GPIO33` |

Фактичні піни налаштовуються у [`SmartParcel/main/config.h`](./SmartParcel/main/config.h).

## Тестування

| Рівень | Команда |
|---|---|
| Unit-тести бекенду | `cd backend && python -m pytest tests/unit -q` |
| Інтеграційні тести бекенду | `cd backend && python -m pytest tests -q` |
| Unit-тести прошивки | `bash SmartParcel/test/run_tests.sh` |
| Сквозні сценарії | див. [`e2e/`](./e2e) |

Перед backend-тестами встановіть dev-залежності:

```bash
cd backend
pip install -r requirements-dev.txt
```

Повна інструкція та тестові чек-листи: [`docs/testing/README.md`](./docs/testing/README.md).

## Документація

- [Загальна архітектура системи](./docs/architecture/01-system-overview.md)
- [Архітектура веб-додатку](./docs/architecture/02-web-app-architecture.md)
- [Архітектура прошивки ESP32](./docs/architecture/03-esp32-firmware.md)
- [Послідовності ключових сценаріїв](./docs/architecture/04-sequence-flows.md)
- [Документація backend](./backend/README.md)
- [Документація firmware](./SmartParcel/README.md)
- [Документація frontend](./frontend/README.md)

## Примітки безпеки

- Не додавайте `.env`, токени, паролі та секрети до Git.
- Задайте довгий випадковий `JWT_SECRET` у продакшені.
- Перед публічним розгортанням увімкніть перевірку TLS-сертифіката прошивки.
- Для публічного інстансу API додайте HTTPS і обмеження частоти запитів.
