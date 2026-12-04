#!/usr/bin/env python3
"""Симулятор пристрою Smart Parcel Tracker.

Імітує ESP32 на боці бекенду:
  1) POST /device/claim      — отримує device_token за tracker_id + PIN
  2) POST /device/records    — шле маршрут по Львову + фінальний запис з ударом (shock=true)
  3) опційно: реєстрація клієнта + POST /parcels, щоб посилка відображалась у фронтенді

Тільки стандартна бібліотека Python — ніяких залежностей.

Приклади:
    python e2e/device_simulator.py --base http://localhost:8000
    python e2e/device_simulator.py --base http://192.168.0.101:8000 --tracker PARCEL-001 --pin 1234
    python e2e/device_simulator.py --tracker PARCEL-777 --pin 4242 --records 8 --bind
"""

from __future__ import annotations

import argparse
import json
import random
import sys
import urllib.error
import urllib.request
import uuid
from datetime import datetime, timedelta, timezone

DEFAULT_BASE = "http://localhost:8000"

# Львів: старт біля опери, рух на північний захід
LVIV_CENTER = (49.8396, 24.0297)


def _post_json(url: str, body: dict, headers: dict | None = None) -> tuple[int, dict | str]:
    """POST application/json. Повертає (status, parsed_body)."""
    data = json.dumps(body).encode()
    hdrs = {"Content-Type": "application/json", "Accept": "application/json"}
    if headers:
        hdrs.update(headers)

    req = urllib.request.Request(url, data=data, headers=hdrs, method="POST")
    try:
        with urllib.request.urlopen(req, timeout=15) as resp:
            raw = resp.read().decode() or "{}"
            try:
                return resp.status, json.loads(raw)
            except json.JSONDecodeError:
                return resp.status, raw
    except urllib.error.HTTPError as e:
        raw = e.read().decode() or "{}"
        try:
            return e.code, json.loads(raw)
        except json.JSONDecodeError:
            return e.code, raw
    except urllib.error.URLError as e:
        print(f"[SIM] network error: {e}")
        sys.exit(2)


def make_records(n: int, *, seed: int = 20261204) -> list[dict]:
    """Маршрут із n точок + фінальний удар.

    Час — на кілька хвилин у майбутнє (валідатор дозволяє <= +10 хв):
    це одночасно новіше за tracker.bound_at (клієнт побачить записи) і
    не ламає RecordIn('time is in the future').
    """
    rng = random.Random(seed)
    base = datetime.now(timezone.utc) + timedelta(seconds=30)
    lat, lon = LVIV_CENTER
    out: list[dict] = []

    for i in range(n):
        lat += rng.uniform(-0.0018, 0.0018)
        lon += rng.uniform(-0.0018, 0.0018)
        out.append(
            {
                "boot_count": 1 + (i // 5),
                "time": (base + timedelta(seconds=25 * i)).strftime("%Y-%m-%dT%H:%M:%SZ"),
                "temp": round(21.0 + rng.uniform(-1.5, 1.5), 2),
                "pressure": round(1003.0 + rng.uniform(-4, 4), 2),
                "shock": False,
                "accel": round(rng.uniform(9.5, 11.5), 2),
                "pitch": round(rng.uniform(-2, 2), 1),
                "roll": round(rng.uniform(-3, 3), 1),
                "lat": round(lat, 6),
                "lng": round(lon, 6),
                "speed": round(rng.uniform(0, 55), 1),
            }
        )

    if out:
        out[-1]["shock"] = True
        out[-1]["accel"] = 31.5
    return out


def _get_json(url: str, headers: dict | None = None) -> tuple[int, object]:
    hdrs = {"Accept": "application/json"}
    if headers:
        hdrs.update(headers)
    req = urllib.request.Request(url, headers=hdrs, method="GET")
    try:
        with urllib.request.urlopen(req, timeout=15) as resp:
            return resp.status, json.loads(resp.read().decode() or "null")
    except urllib.error.HTTPError as e:
        try:
            return e.code, json.loads(e.read().decode() or "null")
        except Exception:
            return e.code, None
    except urllib.error.URLError as e:
        print(f"[SIM] network error: {e}")
        sys.exit(2)


def main() -> int:
    ap = argparse.ArgumentParser(description="Smart Parcel Tracker device simulator")
    ap.add_argument("--base", default=DEFAULT_BASE, help=f"база API (default {DEFAULT_BASE})")
    ap.add_argument("--tracker", default="PARCEL-001", help="tracker_id")
    ap.add_argument("--pin", default="1234", help="4-значний PIN")
    ap.add_argument("--records", type=int, default=6, help="скільки точок маршруту")
    ap.add_argument("--seed", type=int, default=20261204, help="seed генератора маршруту")
    ap.add_argument("--bind", action="store_true",
                    help="створити клієнта й прив'язати трекер через /parcels")
    ap.add_argument("--login", default="sim_client", help="логін клієнта для --bind")
    ap.add_argument("--password", default="SimPass1!", help="пароль клієнта для --bind")
    args = ap.parse_args()

    base = args.base.rstrip("/")
    print(f"[SIM] base       = {base}")
    print(f"[SIM] tracker_id = {args.tracker}, pin = {args.pin}")

    # 1) claim ----------------------------------------------------------------
    status, body = _post_json(f"{base}/device/claim", {"pin": args.pin},
                              {"X-Tracker-Id": args.tracker})
    print(f"[SIM] POST /device/claim -> {status}")
    if status != 201:
        print(f"[SIM] FAILED claim: {body}")
        print("[SIM] трекер має існувати: POST /admin/trackers {id, pin} (потрібен адмін)")
        return 1
    token = body["device_token"]
    print(f"[SIM] device_token = {token[:12]}...")

    # 2) прив'язка до клієнта — ДО інгесту, інакше клієнт не побачить записи
    #    (backend показує клієнту лише записи після tracker.bound_at)
    if args.bind:
        login, password = args.login, args.password
        status, body = _post_json(f"{base}/auth/register", {"login": login, "password": password})
        if status not in (200, 201, 409):
            print(f"[SIM] register -> {status} {body}")
            return 1
        status, body = _post_json(f"{base}/auth/login", {"login": login, "password": password})
        if status != 200:
            print(f"[SIM] login -> {status} {body}")
            return 1
        jwt_ = body["access_token"]
        auth = {"Authorization": f"Bearer {jwt_}"}

        status, body = _post_json(f"{base}/parcels",
                                 {"tracker_id": args.tracker, "pin": args.pin, "name": "E2E посилка"},
                                 auth)
        print(f"[SIM] POST /parcels -> {status} {body}")
        if status != 201:
            return 1
    else:
        auth = {}

    # 3) telemetry ------------------------------------------------------------
    records = make_records(args.records, seed=args.seed)
    print(f"[SIM] sending {len(records)} records (route around Lviv, last = shock)")
    status, body = _post_json(
        f"{base}/device/records",
        {"records": records, "diagnostics": {"bmp": 0, "mpu": 0, "gps": 0, "spiffs": 0}},
        {"X-Tracker-Id": args.tracker, "X-Device-Token": token},
    )
    print(f"[SIM] POST /device/records -> {status}  {body}")
    if status != 201:
        print("[SIM] FAILED ingest")
        return 1

    # той самий батч ще раз — перевірка ідемпотентності
    status2, body2 = _post_json(
        f"{base}/device/records",
        {"records": records, "diagnostics": {"bmp": 0, "mpu": 0, "gps": 0, "spiffs": 0}},
        {"X-Tracker-Id": args.tracker, "X-Device-Token": token},
    )
    print(f"[SIM] repeat ingest -> {status2}  {body2}  (очікуємо accepted=0, duplicates={len(records)})")

    # 4) верифікація через API (як це робить фронтенд) ------------------------
    if auth:
        status, body = _get_json(f"{base}/parcels", auth)
        print(f"[SIM] GET /parcels -> {status} {[p.get('id') for p in body or []]}")

        status, body = _get_json(f"{base}/parcels/{args.tracker}/records?limit=100", auth)
        print(f"[SIM] GET /parcels/{args.tracker}/records -> {status} ({len(body or [])} записів)")

        status, body = _get_json(f"{base}/parcels/{args.tracker}/diagnostics", auth)
        print(f"[SIM] GET diagnostics -> {status} {body}")

    print(f"[SIM] DONE. UI: {base}/login.html  (логін {args.login} / пароль з --password)")
    return 0


if __name__ == "__main__":
    sys.exit(main())