from pydantic import BaseModel, Field


class DeviceClaimIn(BaseModel):
    """Запит на самостійне отримання токена пристроєм (provisioning)."""
    pin: str = Field(min_length=4, max_length=4, pattern=r"^\d{4}$")


class DeviceClaimOut(BaseModel):
    """Токен видається ОДИН раз — пристрій має зберегти його в NVS/flash."""
    device_token: str
