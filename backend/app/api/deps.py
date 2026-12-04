from fastapi import Depends
from fastapi.security import HTTPAuthorizationCredentials, HTTPBearer
from sqlalchemy.ext.asyncio import AsyncSession

from app.core.config import Settings, get_settings
from app.core.exceptions import ForbiddenError, UnauthorizedError
from app.core.security import decode_access_token
from app.db.session import get_session
from app.models import User, UserRole
from app.repositories.record import RecordRepository
from app.repositories.tracker import TrackerRepository
from app.repositories.user import UserRepository
from app.services.alert import AlertService
from app.services.auth import AuthService
from app.services.telemetry import TelemetryService
from app.services.tracker import TrackerService

bearer = HTTPBearer(auto_error=False)


# ---- фабрики сервісів (шар services збирається тут, а не в роутерах) ----
def get_auth_service(session: AsyncSession = Depends(get_session)) -> AuthService:
    return AuthService(UserRepository(session))


def get_tracker_service(session: AsyncSession = Depends(get_session)) -> TrackerService:
    return TrackerService(TrackerRepository(session))


def get_alert_service(session: AsyncSession = Depends(get_session)) -> AlertService:
    return AlertService(TrackerRepository(session))


def get_telemetry_service(
    session: AsyncSession = Depends(get_session),
    settings: Settings = Depends(get_settings),
) -> TelemetryService:
    return TelemetryService(TrackerRepository(session), RecordRepository(session), settings)


# ---- автентифікація / ролі ----
async def get_current_user(
    creds: HTTPAuthorizationCredentials | None = Depends(bearer),
    session: AsyncSession = Depends(get_session),
) -> User:
    if creds is None:
        raise UnauthorizedError()
    payload = decode_access_token(creds.credentials)
    try:
        user_id = int(payload["sub"])
    except (KeyError, ValueError):
        raise UnauthorizedError("Invalid token")
    user = await UserRepository(session).get(user_id)
    if user is None:
        raise UnauthorizedError("User no longer exists")
    return user  # роль береться з БД, а не з токена


async def require_admin(user: User = Depends(get_current_user)) -> User:
    if user.role != UserRole.admin:
        raise ForbiddenError("Admin only")
    return user


async def require_client(user: User = Depends(get_current_user)) -> User:
    if user.role != UserRole.client:
        raise ForbiddenError("Clients only")
    return user
