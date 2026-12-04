from fastapi import APIRouter, Depends

from app.api.deps import get_auth_service
from app.models import UserRole
from app.schemas.auth import Credentials, TokenResponse
from app.services.auth import AuthService

router = APIRouter(prefix="/auth", tags=["auth"])


@router.post("/register", response_model=TokenResponse, status_code=201)
async def register(data: Credentials, svc: AuthService = Depends(get_auth_service)):
    return await svc.register(data.login, data.password)


@router.post("/login", response_model=TokenResponse)
async def login(data: Credentials, svc: AuthService = Depends(get_auth_service)):
    return await svc.login(data.login, data.password, role=UserRole.client)


# /auth/admin прибрано — залишився лише клієнтський вхід
