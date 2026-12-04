from datetime import datetime, timedelta, timezone

from pydantic import BaseModel, ConfigDict, Field, field_validator


class DiagnosticsIn(BaseModel):
    bmp: int = Field(0, ge=0)
    mpu: int = Field(0, ge=0)
    gps: int = Field(0, ge=0)
    spiffs: int = Field(0, ge=0)


class DiagnosticsOut(DiagnosticsIn):
    model_config = ConfigDict(from_attributes=True)


class RecordIn(BaseModel):
    time: datetime = Field(default_factory=lambda: datetime.now(timezone.utc))
    lat: float | None = Field(None, ge=-90, le=90)
    lng: float | None = Field(None, ge=-180, le=180)
    speed: float = Field(0, ge=0, le=500)
    shock: bool = False
    accel: float = Field(0, ge=0, le=500)  # м/с²
    pitch: float = Field(0, ge=-180, le=180)
    roll: float = Field(0, ge=-180, le=180)
    temp: float | None = Field(None, ge=-80, le=150)
    pressure: float | None = Field(None, ge=300, le=1100)
    boot_count: int = Field(0, ge=0)

    @field_validator("time")
    @classmethod
    def to_utc(cls, v: datetime) -> datetime:
        if v.tzinfo is None:
            v = v.replace(tzinfo=timezone.utc)
        v = v.astimezone(timezone.utc)
        if v > datetime.now(timezone.utc) + timedelta(minutes=10):
            raise ValueError("time is in the future")
        return v


class RecordOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    time: datetime
    lat: float | None
    lng: float | None
    speed: float
    shock: bool
    accel: float
    pitch: float
    roll: float
    temp: float | None
    pressure: float | None
    boot_count: int


class DeviceIngest(BaseModel):
    records: list[RecordIn] = Field(min_length=1, max_length=100)
    diagnostics: DiagnosticsIn | None = None


class DeviceIngestResult(BaseModel):
    accepted: int
    duplicates: int


class TestRequest(BaseModel):
    type: str = Field(pattern="^(ping|sensors|simulate)$")


class TestResponse(BaseModel):
    log: list[str]
