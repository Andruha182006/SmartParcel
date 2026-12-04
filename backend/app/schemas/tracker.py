from datetime import datetime

from pydantic import BaseModel, ConfigDict, Field

from app.schemas.alert import AlertSettingsSchema
from app.schemas.record import DiagnosticsOut, RecordOut


class TrackerCreate(BaseModel):
    id: str = Field(pattern=r"^[A-Za-z0-9][A-Za-z0-9-]{2,19}$")
    pin: str = Field(pattern=r"^\d{4}$")


class BindRequest(BaseModel):
    tracker_id: str = Field(min_length=3, max_length=20)
    pin: str = Field(min_length=4, max_length=4)
    name: str | None = Field(None, max_length=100)


class ParcelOut(BaseModel):
    id: str
    name: str


class TrackerAdminOut(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    id: str
    pin: str
    owner: str | None
    created_at: datetime
    bound_at: datetime | None


class TrackerCreated(TrackerAdminOut):
    """Залишено для зворотної сумісності; токен тепер видається через /device/claim."""


class OverviewItem(BaseModel):
    tracker: TrackerAdminOut
    last_record: RecordOut | None
    shocks_24h: int
    diagnostics: DiagnosticsOut | None
    alert_settings: AlertSettingsSchema | None
