"""Integration: provisioning пристрою — POST /device/claim."""

import pytest

from app.core.security import hash_device_token
from app.repositories.tracker import TrackerRepository
from tests.conftest import create_tracker, device_headers


async def test_claim_success_returns_token_and_stores_hash(client, tracker, session_factory):
    resp = await client.post("/device/claim", json={"pin": "1234"},
                             headers={"X-Tracker-Id": tracker})
    assert resp.status_code == 201, resp.text
    token = resp.json()["device_token"]
    assert token and len(token) >= 32

    # у БД лише sha256-хеш, не сам токен
    async with session_factory() as s:
        t = await TrackerRepository(s).get(tracker)
        assert t is not None
        assert t.device_token_hash == hash_device_token(token)
        assert token not in (t.device_token_hash or "")


async def test_claim_then_ingest_works(client, tracker):
    token = (await client.post("/device/claim", json={"pin": "1234"},
                               headers={"X-Tracker-Id": tracker})).json()["device_token"]
    from tests.conftest import make_records

    resp = await client.post("/device/records",
                             json={"records": make_records(1)},
                             headers=device_headers(tracker, token))
    assert resp.status_code == 201, resp.text


async def test_claim_wrong_pin_401(client, tracker):
    resp = await client.post("/device/claim", json={"pin": "9999"},
                             headers={"X-Tracker-Id": tracker})
    assert resp.status_code == 401, resp.text
    assert "Invalid tracker ID or PIN" in resp.text


async def test_claim_unknown_tracker_404(client):
    resp = await client.post("/device/claim", json={"pin": "1234"},
                             headers={"X-Tracker-Id": "NO-SUCH-TRACKER"})
    assert resp.status_code == 404, resp.text
    assert "Tracker not found" in resp.text


async def test_claim_missing_pin_422(client, tracker):
    resp = await client.post("/device/claim", json={},
                             headers={"X-Tracker-Id": tracker})
    assert resp.status_code == 422


async def test_claim_missing_header_422(client, tracker):
    resp = await client.post("/device/claim", json={"pin": "1234"})
    assert resp.status_code == 422  # X-Tracker-Id обов'язковий


async def test_reclaim_rotates_token_and_invalidates_old(client, tracker):
    """Повторний claim ЗАДИЗАЙНОДОЗВОЛЕНО (ре-пейринг після скидання NVS).
    Старий токен при цьому перестає працювати — це головна безпек-властивість."""
    t1 = (await client.post("/device/claim", json={"pin": "1234"},
                            headers={"X-Tracker-Id": tracker})).json()["device_token"]
    t2 = (await client.post("/device/claim", json={"pin": "1234"},
                            headers={"X-Tracker-Id": tracker})).json()["device_token"]
    assert t1 != t2

    from tests.conftest import make_records

    old = await client.post("/device/records", json={"records": make_records(2)},
                            headers=device_headers(tracker, t1))
    assert old.status_code == 401, "старий токен має бути недійсним"

    new = await client.post("/device/records", json={"records": make_records(2, start_s=300)},
                            headers=device_headers(tracker, t2))
    assert new.status_code == 201


async def test_claim_is_idempotent_for_token_usage(client, tracker):
    """Один і той самий токен можна використовувати багаторазово."""
    token = (await client.post("/device/claim", json={"pin": "1234"},
                               headers={"X-Tracker-Id": tracker})).json()["device_token"]
    from tests.conftest import make_records

    for i in range(3):
        resp = await client.post(
            "/device/records",
            json={"records": make_records(1, start_s=30 + i * 120)},
            headers=device_headers(tracker, token),
        )
        assert resp.status_code == 201, resp.text