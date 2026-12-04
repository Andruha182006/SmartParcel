from contextlib import asynccontextmanager
from pathlib import Path

from fastapi import FastAPI, Request
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import JSONResponse
from fastapi.staticfiles import StaticFiles
from sqlalchemy import text

from app.api.routers import admin, auth, device, parcels
from app.core.config import get_settings
from app.core.exceptions import AppError
from app.db.session import SessionFactory, engine
from app.repositories.user import UserRepository
from app.services.auth import AuthService


@asynccontextmanager
async def lifespan(app: FastAPI):
    s = get_settings()
    if s.admin_login and s.admin_password:
        async with SessionFactory() as session, session.begin():
            await AuthService(UserRepository(session)).ensure_admin(s.admin_login, s.admin_password)
    yield
    await engine.dispose()


app = FastAPI(title="Smart Parcel Tracker API", version="1.0.0", lifespan=lifespan)

app.add_middleware(
    CORSMiddleware,
    allow_origins=get_settings().cors_origins,
    allow_methods=["*"],
    allow_headers=["*"],
)


@app.exception_handler(AppError)
async def app_error_handler(_: Request, exc: AppError) -> JSONResponse:
    headers = {"WWW-Authenticate": "Bearer"} if exc.status_code == 401 else None
    return JSONResponse({"detail": exc.detail}, status_code=exc.status_code, headers=headers)


@app.get("/health", tags=["system"])
async def health():
    async with engine.connect() as conn:
        await conn.execute(text("SELECT 1"))
    return {"status": "ok"}


app.include_router(auth.router)
app.include_router(parcels.router)
app.include_router(admin.router)
app.include_router(device.router)

# Автоматичний пошук папки з index.html (фронтендом)
BASE_DIR = Path(__file__).resolve().parent
FRONTEND_DIR = next(
    (
        p for p in [
            BASE_DIR.parent.parent / "frontend",
            BASE_DIR.parent.parent,
            BASE_DIR.parent / "frontend",
            BASE_DIR.parent,
        ]
        if (p / "index.html").exists()
    ),
    None,
)
if FRONTEND_DIR:
    print(f"✅ Фронтенд знайдено: {FRONTEND_DIR}")
    app.mount("/", StaticFiles(directory=str(FRONTEND_DIR), html=True), name="static")
else:
    print("⚠️ index.html не знайдено!")