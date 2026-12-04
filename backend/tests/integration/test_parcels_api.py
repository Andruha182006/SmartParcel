"""Integration: API для фронтенду — /parcels, records, diagnostics, test."""

import pytest

from app.core.security import hash_password
from app.models import Tracker, User, UserRole
from app.repositories.tracker import TrackerRepository
from app.repositories.user import UserRepository
from app.repositories.record import RecordRepository


async def _ingest(client, tid, token, n=5, start_s=30):
    from tests.conftest import make_records

    resp = await client.post(
        "/device/records",
        json={"records": make_records(n, start_s=start_s)},
        headers={"X-Tracker-Id": tid, "X-Device-Token": token},
    )
    assert resp.status_code == 201, resp.text


async def _setup(client, session_factory):
    """Трекер + пристрій із токеном + власник-клієнт."""
    from app.core.security import hash_device_token
    from tests.conftest import device_headers

    tid, token, login = "PARCEL-001", "dev-token-001", "ivan"

    async with session_factory() as s:
        async with s.begin():
            await TrackerRepository(s).add(Tracker(id=tid, pin="1234",
                                                   device_token_hash=hash_device_token(token)))
            u = User(login=login, password_hash=await hash_password("Passw0rd!"), role=UserRole.client)
            await UserRepository(s).add(u)
            user_id = u.id

    # прив'язуємо трекер до клієнта
    reg = await client.post("/auth/login", json={"login": login, "password": "Passw0rd!"})
    assert reg.status_code == 200, reg.text
    jwt_ = reg.json()["access_token"]

    bind = await client.post("/parcels", json={"tracker_id": tid, "pin": "1234", "name": "Коробка 1"},
                             headers={"Authorization": f"Bearer {jwt_}"})
    assert bind.status_code == 201, bind.text
    return tid, token, jwt_, user_id


# ---------------------------------------------------------------- records


async def test_records_limit_and_order(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    await _ingest(client, tid, token, n=5, start_s=30)
    await _ingest(client, tid, token, n=3, start_s=300)

    all_r = await client.get(f"/parcels/{tid}/records", headers={"Authorization": f"Bearer {jwt_}"})
    assert all_r.status_code == 200
    times = [r["time"] for r in all_r.json()]
    assert len(times) == 8
    assert times == sorted(times), "записи мають бути від старого до нового"

    limited = await client.get(f"/parcels/{tid}/records?limit=2",
                               headers={"Authorization": f"Bearer {jwt_}"})
    assert limited.status_code == 200
    rows = limited.json()
    assert len(rows) == 2
    assert [r["time"] for r in rows] == times[-2:], "limit=2 -> два найновіші, у тому ж порядку"

    # новий запис визначає стан пристрою
    assert rows[-1]["time"] == times[-1]


async def test_records_limit_validation(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    for bad in ("0", "1001", "-1"):
        r = await client.get(f"/parcels/{tid}/records?limit={bad}",
                             headers={"Authorization": f"Bearer {jwt_}"})
        assert r.status_code == 422, f"limit={bad} має бути відхилено"


async def test_access_control_other_user_cannot_see(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)

    other = await client.post("/auth/register", json={"login": "petro", "password": "Passw0rd!"})
    assert other.status_code == 201
    other_jwt = other.json()["access_token"]

    r = await client.get(f"/parcels/{tid}/records", headers={"Authorization": f"Bearer {other_jwt}"})
    assert r.status_code == 404, "чужий трекер -> 404, не 403 (не розкриваємо наявність)"


async def test_records_requires_auth(client, session_factory):
    tid, token, _, _ = await _setup(client, session_factory)
    r = await client.get(f"/parcels/{tid}/records")
    assert r.status_code == 401


# ---------------------------------------------------------------- parcels


async def test_my_parcels_list(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    r = await client.get("/parcels", headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 200
    ids = [p["id"] for p in r.json()]
    assert ids == [tid]
    assert r.json()[0]["name"] == "Коробка 1"


async def test_bind_wrong_pin_401(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    r = await client.post("/parcels", json={"tracker_id": tid, "pin": "0000"},
                          headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 401


async def test_unbind_removes_access(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    d = await client.delete(f"/parcels/{tid}", headers={"Authorization": f"Bearer {jwt_}"})
    assert d.status_code == 204

    r = await client.get(f"/parcels/{tid}/records", headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 404, "після відв'язування записів більше не видно"


# ---------------------------------------------------------------- diagnostics / test


async def test_diagnostics_endpoint(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    await client.post(
        "/device/records",
        json={"records": [{"time": "2026-12-03T18:00:00Z", "boot_count": 1}],
              "diagnostics": {"bmp": 101, "mpu": 0, "gps": 301, "spiffs": 0}},
        headers={"X-Tracker-Id": tid, "X-Device-Token": token},
    )
    r = await client.get(f"/parcels/{tid}/diagnostics", headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 200
    assert r.json()["bmp"] == 101 and r.json()["gps"] == 301


async def test_run_test_sensors(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    r = await client.post(f"/parcels/{tid}/test", json={"type": "sensors"},
                          headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 200
    log = r.json()["log"]
    assert any("BMP280" in line for line in log)
    assert any("MPU6050" in line for line in log)


async def test_run_test_pong(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    r = await client.post(f"/parcels/{tid}/test", json={"type": "ping"},
                          headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 200
    assert "log" in r.json()


async def test_run_test_simulate_forbidden_when_disabled(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    r = await client.post(f"/parcels/{tid}/test", json={"type": "simulate"},
                          headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 403
    assert "Simulation is disabled" in r.text


async def test_run_test_invalid_type_422(client, session_factory):
    tid, token, jwt_, _ = await _setup(client, session_factory)
    r = await client.post(f"/parcels/{tid}/test", json={"type": "hack"},
                          headers={"Authorization": f"Bearer {jwt_}"})
    assert r.status_code == 422


# ---------------------------------------------------------------- auth


async def test_register_creates_client_only(client):
    r = await client.post("/auth/register", json={"login": "NewUser", "password": "Passw0rd!"})
    assert r.status_code == 201
    assert r.json()["role"] == "client"
    assert r.json()["token_type"] == "bearer"


async def test_register_normalizes_login_and_rejects_duplicates(client):
    await client.post("/auth/register", json={"login": "ivan", "password": "Passw0rd!"})
    dup = await client.post("/auth/register", json={"login": "IVAN", "password": "Passw0rd!"})
    assert dup.status_code == 409
    assert "User already exists" in dup.text


async def test_login_wrong_password_401(client):
    await client.post("/auth/register", json={"login": "ivan", "password": "Passw0rd!"})
    r = await client.post("/auth/login", json={"login": "ivan", "password": "wrong-pass"})
    assert r.status_code == 401


async def test_health_endpoint(client):
    r = await client.get("/health")
    assert r.status_code == 200
    assert r.json()["status"] == "ok"