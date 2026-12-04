"""Спільні налаштування тестів Smart Parcel Tracker (без доступу до БД).

Тут лише:
  - змінні оточення ДО імпорту app (engine створюється на імпорті);
  - хелпери для побудови даних (record factory, заголовки пристрою).

Усе, що потребує PostgreSQL, живе в tests/integration/conftest.py — тому
unit-тести запускаються без БД:  python -m pytest tests/unit

Змінні оточення:
  TEST_DATABASE_URL     — БД для тестів (default postgresql+asyncpg://spt:spt@localhost:5432/spt_test)
  TEST_DB_ADMIN_URL     — з'єднання для CREATE DATABASE (default .../spt)
  TEST_DB_NAME          — ім'я БД, яку створити (default spt_test)
"""

import os

# --- env до імпорту app ----------------------------------------------------
TEST_DB_NAME = os.environ.get("TEST_DB_NAME", "spt_test")
TEST_DB_URL = os.environ.get(
    "TEST_DATABASE_URL", f"postgresql+asyncpg://spt:spt@localhost:5432/{TEST_DB_NAME}"
)
TEST_DB_ADMIN_URL = os.environ.get("TEST_DB_ADMIN_URL", "postgresql+asyncpg://spt:spt@localhost:5432/spt")

os.environ["DATABASE_URL"] = TEST_DB_URL          # app.core.config читає саме її
os.environ.setdefault("JWT_SECRET", "test-secret-not-for-prod-0123456789abcdef")  # >=32 bytes
os.environ.setdefault("JWT_ALGORITHM", "HS256")
os.environ.setdefault("ACCESS_TOKEN_TTL_MINUTES", "60")
os.environ.setdefault("CORS_ORIGINS", '["http://testserver"]')
os.environ.setdefault("ENABLE_SIMULATION", "false")

from app.core.config import get_settings  # noqa: E402

get_settings.cache_clear()

from app.main import app  # noqa: E402,F401  (імпорт реєструє роутери)


# --- хелпери ----------------------------------------------------------------


def make_records(n: int = 20, *, start_s: int = 30, step_s: int = 5):
    """n записів з унікальним UTC-часом (UNIQUE(tracker_id, time)).

    Час генерується відносно «зараз»: +start_s … +start_s+(n-1)*step_s секунд.
    Це водночас:
      * не в майбутньому далі 10 хв (валідатор RecordIn);
      * новіше за tracker.bound_at — тому клієнт їх бачить (див. ensure_access).
    """
    from datetime import datetime, timedelta, timezone

    base = datetime.now(timezone.utc) + timedelta(seconds=start_s)

    out = []
    for i in range(n):
        ts = (base + timedelta(seconds=i * step_s)).strftime("%Y-%m-%dT%H:%M:%SZ")
        out.append(
            {
                "boot_count": 1 + (i % 3),
                "time": ts,
                "lat": 49.825 + i * 0.001,
                "lng": 24.011 + i * 0.001,
                "speed": float(i % 60),
                "shock": (i == n - 1),          # останній запис — удар
                "accel": 31.5 if i == n - 1 else 10.0,
                "pitch": -0.0,
                "roll": 4.5,
                "temp": 29.5,
                "pressure": 994.0,
            }
        )
    return out


def device_headers(tracker_id: str, token: str) -> dict:
    return {"X-Tracker-Id": tracker_id, "X-Device-Token": token}


def auth_headers(token: str) -> dict:
    return {"Authorization": f"Bearer {token}"}


async def create_tracker(session_factory, tracker_id: str = "PARCEL-001", pin: str = "1234", *, with_token=None):
    """Створює трекер напряму в БД; with_token=None -> без токена (як у /admin/trackers)."""
    from app.core.security import hash_device_token
    from app.models import Tracker
    from app.repositories.tracker import TrackerRepository

    async with session_factory() as session:
        async with session.begin():
            t = Tracker(
                id=tracker_id,
                pin=pin,
                device_token_hash=hash_device_token(with_token) if with_token else None,
            )
            await TrackerRepository(session).add(t)
    return tracker_id