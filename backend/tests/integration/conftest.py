"""Фікстури інтеграційних тестів: реальна PostgreSQL + FastAPI app in-process.

Що відбувається:
  1. db_ready     — створює тестову БД (якщо немає) і накачує Alembic-міграції;
  2. engine       — async-engine на тестову БД;
  3. db           — сесія з commit при успіху (як у продакшені);
  4. client       — httpx ASGITransport: HTTP без мережі, get_session підмінено;
  5. clean_tables — TRUNCATE після кожного тесту (ізоляція + повторні запуски).
"""

import asyncio
import os

import pytest
import pytest_asyncio
from sqlalchemy import text
from sqlalchemy.ext.asyncio import async_sessionmaker, create_async_engine
from sqlalchemy.pool import NullPool

from tests.conftest import TEST_DB_ADMIN_URL, TEST_DB_NAME, TEST_DB_URL, create_tracker  # noqa: F401


async def _create_database_if_missing() -> None:
    admin = create_async_engine(TEST_DB_ADMIN_URL)
    conn = await admin.connect()
    try:
        await conn.execution_options(isolation_level="AUTOCOMMIT")
        exists = await conn.execute(
            text("SELECT 1 FROM pg_database WHERE datname = :n"), {"n": TEST_DB_NAME}
        )
        if not exists.first():
            await conn.execute(text(f'CREATE DATABASE "{TEST_DB_NAME}"'))
            print(f"[conftest] created test database: {TEST_DB_NAME}")
    finally:
        await conn.close()
        await admin.dispose()


def _run_migrations() -> None:
    from alembic import command
    from alembic.config import Config

    ini = os.path.join(os.path.dirname(__file__), "..", "..", "alembic.ini")
    cfg = Config(os.path.abspath(ini))
    cfg.set_main_option("sqlalchemy.url", TEST_DB_URL)
    command.upgrade(cfg, "head")
    print("[conftest] alembic upgrade head -> OK")


_PREPARED = False


def _prepare_database_once() -> None:
    global _PREPARED
    if _PREPARED:
        return
    try:
        asyncio.run(_create_database_if_missing())
        _run_migrations()
        _PREPARED = True
    except Exception as exc:  # noqa: BLE001
        raise RuntimeError(
            f"\n[conftest] НЕ ВДАЛОСЯ ПІДГОТУВАТИ ТЕСТОВУ БД: {exc}\n"
            f"  TEST_DATABASE_URL = {TEST_DB_URL}\n"
            f"  TEST_DB_ADMIN_URL = {TEST_DB_ADMIN_URL}\n"
            f"  Переконайтесь, що PostgreSQL запущений і роль може створювати БД,\n"
            f"  або вкажіть робочі URL у змінних оточення.\n"
        ) from exc


@pytest.fixture(scope="session")
def db_ready():
    _prepare_database_once()
    return True


@pytest_asyncio.fixture
async def engine(db_ready):
    """Engine на тест (function-scoped): pytest-asyncio дає кожному тесту
    свій event loop, тому session-scoped async-engine ламав би з'єднання."""
    eng = create_async_engine(TEST_DB_URL, pool_pre_ping=True, poolclass=NullPool)
    yield eng
    await eng.dispose()


@pytest_asyncio.fixture
async def session_factory(engine):
    return async_sessionmaker(engine, expire_on_commit=False)


@pytest_asyncio.fixture
async def db(session_factory):
    async with session_factory() as session:
        async with session.begin():
            yield session


@pytest.fixture
def app_client(engine, session_factory):
    from app.db.session import get_session

    async def _override_get_session():
        async with session_factory() as session:
            async with session.begin():
                yield session

    from app.main import app

    app.dependency_overrides[get_session] = _override_get_session
    yield app
    app.dependency_overrides.clear()


@pytest.fixture
async def client(app_client):
    from httpx import ASGITransport, AsyncClient

    async with AsyncClient(transport=ASGITransport(app=app_client), base_url="http://testserver") as c:
        yield c


@pytest.fixture(autouse=True)
async def clean_tables(engine):
    """Чистимо таблиці + скидаємо in-memory rate-limiter /device/claim
    (5 спроб на трекер за 15 хв — інакше тести «вибивають» однаковим tracker_id)."""
    from app.core.rate_limit import claim_limiter
    from app.db.base import Base

    claim_limiter.reset()
    yield
    async with engine.begin() as conn:
        for table in reversed(Base.metadata.sorted_tables):
            await conn.execute(text(f'TRUNCATE "{table.name}" RESTART IDENTITY CASCADE'))


# --- фабрики даних ----------------------------------------------------------


@pytest.fixture
async def tracker(session_factory):
    return await create_tracker(session_factory)


@pytest.fixture
async def claimed_tracker(session_factory, client):
    """Трекер без токена; claim через API — як реальний пристрій."""
    tid = await create_tracker(session_factory)
    resp = await client.post(
        "/device/claim", json={"pin": "1234"}, headers={"X-Tracker-Id": tid}
    )
    assert resp.status_code == 201, resp.text
    return tid, resp.json()["device_token"]


@pytest.fixture
async def user_token(client):
    resp = await client.post("/auth/register", json={"login": "ivan", "password": "Passw0rd!"})
    assert resp.status_code == 201, resp.text
    return resp.json()["access_token"]


@pytest.fixture
async def other_user_token(client):
    resp = await client.post("/auth/register", json={"login": "petro", "password": "Passw0rd!"})
    assert resp.status_code == 201, resp.text
    return resp.json()["access_token"]


@pytest.fixture
async def admin_token(session_factory):
    """Адмін напряму в БД: реєстрація створює лише клієнтів, а /auth/admin прибрано."""
    from app.core.security import create_access_token, hash_password
    from app.models import User, UserRole
    from app.repositories.user import UserRepository

    async with session_factory() as session:
        async with session.begin():
            u = User(login="root", password_hash=await hash_password("AdminPass1!"), role=UserRole.admin)
            await UserRepository(session).add(u)
            uid = u.id
    return create_access_token(uid, UserRole.admin.value)