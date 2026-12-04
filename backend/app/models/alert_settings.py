from sqlalchemy import Boolean, Float, ForeignKey, String, text
from sqlalchemy.orm import Mapped, mapped_column

from app.db.base import Base


class AlertSettings(Base):
    """Налаштування тривог. Один власник на трекер → ключ = tracker_id.
    Видаляється разом із відв'язуванням трекера. Сила удару — м/с²."""

    __tablename__ = "alert_settings"

    tracker_id: Mapped[str] = mapped_column(
        String(20), ForeignKey("trackers.id", ondelete="CASCADE"), primary_key=True
    )
    enabled: Mapped[bool] = mapped_column(Boolean, server_default=text("false"), default=False)
    temp_max: Mapped[float] = mapped_column(Float, default=30.0)
    temp_min: Mapped[float | None] = mapped_column(Float)
    max_shocks: Mapped[int] = mapped_column(default=3)
    shock_threshold: Mapped[float] = mapped_column(Float, default=25.0)
