# End-to-End Testing — Smart Parcel Tracker

The `device_simulator.py` script emulates an ESP32 device against the real backend:
token claim → client binding → sending a route across Lviv → shock event → API verification.

Uses only the Python standard library — zero external dependencies required.

---

## 1. Start the System

```powershell
cd C:\Users\Admin\Desktop\SmartParcel

# PostgreSQL + API (backend listens on :8001 in docker-compose, mapped to :8000)
docker compose -f backend\docker-compose.yml up --build -d
```

The tracker must exist in the registry. Via API (requires an admin token — see known issue with `/auth/admin`):

```powershell
curl.exe -sS -X POST http://localhost:8000/admin/trackers ^
  -H "Content-Type: application/json" -H "Authorization: Bearer <ADMIN_JWT>" ^
  -d "{\"id\":\"PARCEL-001\",\"pin\":\"1234\"}"
```

or directly in the database:

```sql
INSERT INTO trackers (id, pin, created_at) VALUES ('PARCEL-001', '1234', now());
```

## 2. Run the Simulator

```powershell
python e2e\device_simulator.py `
  --base http://localhost:8000 `
  --tracker PARCEL-001 --pin 1234 `
  --records 6 --bind
```

Expected output:

```text
[SIM] POST /device/claim -> 201
[SIM] device_token = mKG6kbr0h0qf...
[SIM] POST /parcels -> 201 {'id': 'PARCEL-001', 'name': 'E2E parcel'}
[SIM] POST /device/records -> 201  {'accepted': 6, 'duplicates': 0}
[SIM] repeat ingest -> 201  {'accepted': 0, 'duplicates': 6}  (expected accepted=0, duplicates=6)
[SIM] GET /parcels/PARCEL-001/records -> 200 (6 records)
[SIM] GET diagnostics -> 200 {'bmp': 0, 'mpu': 0, 'gps': 0, 'spiffs': 0}
```

What this proves:
- provisioning works (`201` + token stored as a SHA-256 hash in the database);
- batch ingestion works;
- **idempotency**: resending the exact same batch returns `accepted: 0, duplicates: 6` (`ON CONFLICT DO NOTHING`);
- device binding + access permissions work (`GET /parcels` → `200`);
- all records are visible to the bound tracker, sorted chronologically;
- the final record includes `shock: true` (providing an event to display in the frontend).

## 3. Verify in the Frontend

```text
http://localhost:8000/login.html
login: sim_client / password: SimPass1! (value of --password)
```

Expected result: the parcel `E2E parcel` appears in the list, along with the route on the Lviv map, a red shock marker, the accelerometer chart, and `0/0/0/0` diagnostics.

## 4. Parameters

| Flag | Default | Description |
|---|---|---|
| `--base` | `http://localhost:8000` | Base API URL |
| `--tracker` | `PARCEL-001` | `tracker_id` |
| `--pin` | `1234` | 4-digit PIN |
| `--records` | `6` | Number of route waypoints |
| `--seed` | `20261204` | Route generator seed (for reproducible routes) |
| `--bind` | off | Create a client account and bind the tracker |
| `--login` / `--password` | `sim_client` / `SimPass1!` | Client credentials for `--bind` |

## 5. Notes

- **Execution order matters**: binding (`--bind`) runs **before** ingestion because the backend only exposes records created after `tracker.bound_at` to the client.
- Record timestamps are generated a few minutes into the future: valid for the client and within the validator's tolerance (`<= +10 min`).
- The route is a pseudo-random path around Lviv city center (`49.8396, 24.0297`) ending with a shock event.
- The simulator uses the exact same HTTP requests as the firmware (`main/backend_client.c`), validating the identical API contract.
