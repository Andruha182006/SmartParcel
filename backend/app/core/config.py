from functools import lru_cache

from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(env_file=".env", extra="ignore")

    database_url: str
    jwt_secret: str
    jwt_algorithm: str = "HS256"
    access_token_ttl_minutes: int = 720
    cors_origins: list[str] = ["http://localhost:5500"]

    admin_login: str | None = None
    admin_password: str | None = None

    enable_simulation: bool = False
    records_max_limit: int = 1000


@lru_cache
def get_settings() -> Settings:
    return Settings()  # type: ignore[call-arg]
