from pydantic import BaseModel, Field

from app.models.user import UserRole


class Credentials(BaseModel):
    login: str = Field(min_length=3, max_length=64)
    password: str = Field(min_length=6, max_length=128)


class TokenResponse(BaseModel):
    login: str
    role: UserRole
    access_token: str
    token_type: str = "bearer"
