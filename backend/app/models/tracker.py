from datetime import datetime

from sqlalchemy import DateTime, ForeignKey, String, func
from sqlalchemy.orm import Mapped, mapped_column, relationship

from app.db.base import Base
from app.models.alert_settings import AlertSettings
from app.models.diagnostics import TrackerDiagnostics
from app.models.user import User


class Tracker(Base):
    __tablename__ = "trackers"

    id: Mapped[str] = mapped_column(String(20), primary_key=True)  # напр. PARCEL-001
    pin: Mapped[str] = mapped_column(String(4))
    # SHA-256 токена пристрою. NULL — пристрій ще не пройшов provisioning (claim).
    device_token_hash: Mapped[str | None] = mapped_column(String(64), nullable=True)
    owner_id: Mapped[int | None] = mapped_column(
        ForeignKey("users.id", ondelete="SET NULL"), index=True
    )
    label: Mapped[str | None] = mapped_column(String(100))  # назва посилки в клієнта
    bound_at: Mapped[datetime | None] = mapped_column(DateTime(timezone=True))
    created_at: Mapped[datetime] = mapped_column(DateTime(timezone=True), server_default=func.now())

    owner: Mapped[User | None] = relationship(lazy="selectin")
    diagnostics: Mapped[TrackerDiagnostics | None] = relationship(
        cascade="all, delete-orphan", lazy="selectin", uselist=False
    )
    alert_settings: Mapped[AlertSettings | None] = relationship(
        cascade="all, delete-orphan", lazy="selectin", uselist=False
    )
