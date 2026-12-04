"""Integration: прийом телеметрії — POST /device/records.

Головне тут — ідемпотентність через UNIQUE(tracker_id, time)
+ ON CONFLICT DO NOTHING у RecordRepository.bulk_insert.
"""

import pytest

from app.repositories.record import RecordRepository
from app.repositories.tracker import TrackerRepository
from tests.conftest import (
    create_tracker,
    device_headers,
    make_records,
)


@pytest.fixture
async def claimed(session_factory, client):
    tid = await create_tracker(session_factory)
    token = (
        await client.post("/device/claim", json={"pin": "1234"},
                          headers={"X-Tracker-Id": tid})
    ).json()["device_token"]
    return tid, token


async def _db_count(session_factory, tid: str) -> int:
    async with session_factory() as s:
        rows = await RecordRepository(s).list_for_tracker(tid, since=None, limit=1000)
        return len(rows)


async def test_ingest_batch_of_20(client, claimed, session_factory):
    tid, token = claimed
    records = make_records(20)

    resp = await client.post(
        "/device/records",
        json={"records": records, "diagnostics": {"bmp": 0, "mpu": 0, "gps": 0, "spiffs": 0}},
        headers=device_headers(tid, token),
    )
    assert resp.status_code == 201, resp.text
    assert resp.json() == {"accepted": 20, "duplicates": 0}

    assert await _db_count(session_factory, tid) == 20


async def test_ingest_is_idempotent(client, claimed, session_factory):
    """Той самий батч двічі -> другий раз 0 accepted, 20 duplicates."""
    tid, token = claimed
    payload = {"records": make_records(20), "diagnostics": {"bmp": 0, "mpu": 0, "gps": 0, "spiffs": 0}}

    r1 = await client.post("/device/records", json=payload, headers=device_headers(tid, token))
    assert r1.status_code == 201
    assert r1.json() == {"accepted": 20, "duplicates": 0}

    r2 = await client.post("/device/records", json=payload, headers=device_headers(tid, token))
    assert r2.status_code == 201
    assert r2.json() == {"accepted": 0, "duplicates": 20}

    assert await _db_count(session_factory, tid) == 20  # не подвоїлось


async def test_partial_duplicates(client, claimed):
    tid, token = claimed
    first = make_records(5)
    await client.post("/device/records", json={"records": first}, headers=device_headers(tid, token))

    # ті самі 5 + 3 нових
    mixed = first + make_records(3, start_s=300)
    resp = await client.post("/device/records", json={"records": mixed},
                             headers=device_headers(tid, token))
    assert resp.status_code == 201
    assert resp.json() == {"accepted": 3, "duplicates": 5}


async def test_invalid_token_401(client, claimed):
    tid, _ = claimed
    resp = await client.post(
        "/device/records",
        json={"records": make_records(1)},
        headers=device_headers(tid, "wrong-token"),
    )
    assert resp.status_code == 401
    assert "Invalid device credentials" in resp.text


async def test_corrupted_json_422(client, claimed):
    tid, token = claimed
    resp = await client.post(
        "/device/records",
        content=b'{"records": [ {"boot_count": 1, "time": ',  # обірваний JSON
        headers={**device_headers(tid, token), "Content-Type": "application/json"},
    )
    assert resp.status_code == 422
    body = resp.json()
    assert "detail" in body


async def test_missing_headers_422(client, claimed):
    tid, _ = claimed
    resp = await client.post("/device/records", json={"records": make_records(1)})
    assert resp.status_code == 422  # X-Tracker-Id / X-Device-Token обов'язкові


async def test_invalid_payload_422(client, claimed):
    tid, token = claimed
    # lat=999 -> помилка валідації схеми
    bad = make_records(1)
    bad[0]["lat"] = 999.0
    resp = await client.post("/device/records", json={"records": bad},
                             headers=device_headers(tid, token))
    assert resp.status_code == 422
    assert "detail" in resp.json()


async def test_ingest_updates_diagnostics(client, claimed, session_factory):
    tid, token = claimed
    diag = {"bmp": 101, "mpu": 0, "gps": 301, "spiffs": 0}
    resp = await client.post(
        "/device/records",
        json={"records": make_records(2), "diagnostics": diag},
        headers=device_headers(tid, token),
    )
    assert resp.status_code == 201

    async with session_factory() as s:
        t = await TrackerRepository(s).get(tid)
        assert t.diagnostics is not None
        assert t.diagnostics.bmp == 101
        assert t.diagnostics.gps == 301
        assert t.diagnostics.mpu == 0


async def test_future_records_rejected(client, claimed):
    tid, token = claimed
    bad = make_records(1)
    bad[0]["time"] = "2099-01-01T00:00:00Z"
    resp = await client.post("/device/records", json={"records": bad},
                             headers=device_headers(tid, token))
    assert resp.status_code == 422
    assert "time is in the future" in resp.text


async def test_unknown_tracker_with_valid_token_401(client):
    # трекера не існує -> 401 (не розкриваємо наявність)
    resp = await client.post(
        "/device/records",
        json={"records": make_records(1)},
        headers=device_headers("UNKNOWN", "some-token"),
    )
    assert resp.status_code == 401