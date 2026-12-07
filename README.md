# SmartParcel

**SmartParcel** is an IoT system for parcel tracking. The ESP32 firmware collects temperature, atmospheric pressure, acceleration, shock events, and GPS coordinates, buffers telemetry offline, and transmits it to a FastAPI backend. The data is visualized in a web interface via interactive maps and charts.

```mermaid
flowchart LR
    Device[ESP32 Tracker<br/>C / ESP-IDF]
    API[FastAPI Backend<br/>Python]
    DB[(PostgreSQL)]
    Web[Web Interface<br/>HTML / CSS / JavaScript]

    Device -->|HTTP/JSON<br/>Tracker ID + Device Token| API
    Device -->|I2C / UART / GPIO| Sensors[BMP280 / MPU6050 / GPS]
    API -->|asyncpg| DB
    Web -->|JWT + REST API| API
```

## Features

- 📍 Real-time monitoring of coordinates, speed, and tracker status
- 🌡️ Temperature and atmospheric pressure data collection
- 💥 Detection of physical shocks and motion disturbances
- 📴 Offline telemetry buffering in SPIFFS with automatic retry
- 🔐 Device provisioning via PIN and token-based authentication
- 👤 Role-based access control (User and Administrator)
- 🗺️ Route map, telemetry charts, and sensor diagnostics
- ⚙️ Configurable alert thresholds and manual test actions

## Project Structure

| Component | Description | Technologies |
|---|---|---|
| [`SmartParcel/`](./SmartParcel) | ESP32 firmware and hardware configuration | C, ESP-IDF, FreeRTOS |
| [`backend/`](./backend) | REST API, authentication, database, and migrations | Python, FastAPI, SQLAlchemy, PostgreSQL |
| [`frontend/`](./frontend) | User and administrator client dashboard | HTML, CSS, JavaScript |
| [`docs/`](./docs) | Architecture, diagrams, and testing documentation | Markdown, Mermaid, Draw.io |
| [`e2e/`](./e2e) | End-to-end testing tools and scenarios | Python, pytest, httpx |

## Quick Start

Prerequisites:

- [ESP-IDF 6.1.1](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/get-started/) for building firmware
- Python 3.11+
- Docker and Docker Compose
- A modern web browser

### 1. Running the Backend

```bash
cd backend
cp .env.example .env
# Set JWT_SECRET, ADMIN_LOGIN, and ADMIN_PASSWORD in the .env file

docker compose up --build
```

The API will be available at:

- API: `http://localhost:8000`
- Swagger UI: `http://localhost:8000/docs`
- Health Check: `http://localhost:8000/health`

Alternatively, you can run the backend locally:

```bash
cd backend
python -m venv .venv
source .venv/bin/activate        # Linux/macOS
# .venv\Scripts\Activate.ps1     # Windows PowerShell

pip install -r requirements.txt
alembic upgrade head
uvicorn app.main:app --reload
```

### 2. Opening the Web Interface

Via FastAPI:

```text
http://localhost:8000/login.html
```

Using a standalone development server:

```bash
cd frontend
npx serve .
```

If the frontend and API are hosted on different origins, configure the API URL in [`frontend/api.js`](./frontend/api.js):

```javascript
window.SPT_API_URL = "http://localhost:8000";
```

### 3. Building and Flashing the ESP32

```bash
cd SmartParcel
idf.py set-target esp32
idf.py build
idf.py -p COM5 flash monitor
```

Replace `COM5` with your serial port on Windows or `/dev/ttyUSB0` on Linux.

Pin mappings, network settings, and transmission intervals are configured in [`SmartParcel/main/config.h`](./SmartParcel/main/config.h). Detailed instructions can be found in [`SmartParcel/README.md`](./SmartParcel/README.md).

## Device Provisioning

Typical tracker lifecycle:

1. Firmware reads the tracker ID and PIN from NVS or fallback configuration.
2. ESP32 connects to Wi-Fi.
3. The device calls `POST /device/claim` and receives an authentication token.
4. The token is saved to NVS.
5. Telemetry records are sent in batches to `POST /device/records`.

If the network connection is lost, records are appended to the `telemetry.jsonl` log file in SPIFFS. Once connectivity is restored, buffered records are retransmitted in batches.

## Key Endpoints

| Method | Path | Description |
|---|---|---|
| `POST` | `/auth/register` | User registration |
| `POST` | `/auth/login` | User login |
| `POST` | `/auth/admin` | Administrator login |
| `GET` | `/parcels` | List parcels |
| `POST` | `/parcels` | Bind a parcel to a tracker |
| `GET` | `/parcels/{id}/records` | Telemetry history |
| `GET` | `/parcels/{id}/diagnostics` | Sensor diagnostics |
| `PUT` | `/parcels/{id}/alerts` | Configure alert thresholds |
| `POST` | `/device/claim` | Claim device authentication token |
| `POST` | `/device/records` | Upload telemetry records |
| `GET` | `/admin/overview` | System overview for administrators |

The complete endpoint list and request schemas are available in Swagger UI: `http://localhost:8000/docs`.

## Telemetry Payload Format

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

Resending a record with the same tracker ID and timestamp will not create duplicates due to a unique index constraint in the database.

## Hardware Configuration

| Module | Interface | Default ESP32 Pins |
|---|---|---|
| ESP32 DEVKIT V1 | — | Target `esp32` |
| BMP280 | I2C | SDA `GPIO21`, SCL `GPIO22` |
| MPU6050 | I2C | SDA `GPIO18`, SCL `GPIO19` |
| NEO-6M GPS | UART | RX `GPIO16`, TX `GPIO17` |
| Button / Reed Switch | GPIO / EXT0 | `GPIO33` |

Actual pin assignments can be customized in [`SmartParcel/main/config.h`](./SmartParcel/main/config.h).

## Testing

| Level | Command |
|---|---|
| Backend Unit Tests | `cd backend && python -m pytest tests/unit -q` |
| Backend Integration Tests | `cd backend && python -m pytest tests -q` |
| Firmware Unit Tests | `bash SmartParcel/test/run_tests.sh` |
| End-to-End Scenarios | see [`e2e/`](./e2e) |

Before running backend tests, install development dependencies:

```bash
cd backend
pip install -r requirements-dev.txt
```

Full testing instructions and checklists: [`docs/testing/README.md`](./docs/testing/README.md).

## Documentation

- [System Overview Architecture](./docs/architecture/01-system-overview.md)
- [Web Application Architecture](./docs/architecture/02-web-app-architecture.md)
- [ESP32 Firmware Architecture](./docs/architecture/03-esp32-firmware.md)
- [Key Scenario Sequence Flows](./docs/architecture/04-sequence-flows.md)
- [Backend Documentation](./backend/README.md)
- [Firmware Documentation](./SmartParcel/README.md)
- [Frontend Documentation](./frontend/README.md)

## Security Notes

- Never commit `.env`, tokens, passwords, or secrets to Git.
- Use a long, randomly generated `JWT_SECRET` in production.
- Enable TLS certificate verification on the firmware before public deployment.
- Configure HTTPS and rate limiting for publicly exposed API instances.
