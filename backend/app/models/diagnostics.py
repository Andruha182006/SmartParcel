from datetime import datetime

from sqlalchemy import DateTime, ForeignKey, String, func
from sqlalchemy.orm import Mapped, mapped_column

from app.db.base import Base


class TrackerDiagnostics(Base):
    """Останні коди діагностики модулів (0 = ОК)."""

    __tablename__ = "tracker_diagnostics"

    tracker_id: Mapped[str] = mapped_column(
        String(20), ForeignKey("trackers.id", ondelete="CASCADE"), primary_key=True
    )
    bmp: Mapped[int] = mapped_column(default=0)
    mpu: Mapped[int] = mapped_column(default=0)
    gps: Mapped[int] = mapped_column(default=0)
    spiffs: Mapped[int] = mapped_column(default=0)
    updated_at: Mapped[datetime] = mapped_column(
        DateTime(timezone=True), server_default=func.now(), onupdate=func.now()
    )
