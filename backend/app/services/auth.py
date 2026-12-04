from sqlalchemy.exc import IntegrityError

from app.core.exceptions import ConflictError, UnauthorizedError
from app.core.security import (
    DUMMY_HASH,
    create_access_token,
    hash_password,
    verify_password,
)
from app.models import User, UserRole
from app.repositories.user import UserRepository
from app.schemas.auth import TokenResponse


def normalize_login(login: str) -> str:
    return login.strip().lower()


class AuthService:
    def __init__(self, users: UserRepository) -> None:
        self.users = users

    @staticmethod
    def _token(user: User) -> TokenResponse:
        return TokenResponse(
            login=user.login,
            role=user.role,
            access_token=create_access_token(user.id, user.role.value),
        )

    async def register(self, login: str, password: str) -> TokenResponse:
        login = normalize_login(login)
        if await self.users.get_by_login(login):
            raise ConflictError("User already exists")
        user = User(login=login, password_hash=await hash_password(password), role=UserRole.client)
        try:
            await self.users.add(user)
        except IntegrityError:
            raise ConflictError("User already exists")
        return self._token(user)

    async def login(self, login: str, password: str, *, role: UserRole | None = None) -> TokenResponse:
        user = await self.users.get_by_login(normalize_login(login))
        # Перевіряємо хеш завжди — однаковий час відповіді для існуючого й неіснуючого логіна
        ok = await verify_password(user.password_hash if user else DUMMY_HASH, password)
        if not user or not ok or (role is not None and user.role != role):
            raise UnauthorizedError("Invalid login or password")
        return self._token(user)

    async def ensure_admin(self, login: str, password: str) -> None:
        """Створює користувача зі змінних оточення (лише клієнтська роль)."""
        login = normalize_login(login)
        user = await self.users.get_by_login(login)
        if user is not None:
            # Якщо раніше був адмін — переводимо на клієнтську роль
            if user.role != UserRole.client:
                user.role = UserRole.client
            return
        await self.users.add(
            User(login=login, password_hash=await hash_password(password), role=UserRole.client)
        )
