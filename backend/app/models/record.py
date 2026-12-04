from datetime import datetime

from sqlalchemy import BigInteger, Boolean, DateTime, Float, ForeignKey, String, UniqueConstraint
from sqlalchemy.orm import Mapped, mapped_column

from app.db.base import Base


class Record(Base):
    __tablename__ = "records"
    # Унікальність (tracker_id, time) робить повторну відправку пакета пристроєм ідемпотентною
    # і водночас є індексом для вибірки "останні N записів трекера".
    __table_args__ = (UniqueConstraint("tracker_id", "time", name="uq_records_tracker_time"),)

    id: Mapped[int] = mapped_column(BigInteger, primary_key=True)
    tracker_id: Mapped[str] = mapped_column(
        String(20), ForeignKey("trackers.id", ondelete="CASCADE")
    )
    time: Mapped[datetime] = mapped_column(DateTime(timezone=True))
    lat: Mapped[float | None] = mapped_column(Float)  # NULL, якщо GPS без фіксації
    lng: Mapped[float | None] = mapped_column(Float)
    speed: Mapped[float] = mapped_column(Float, default=0.0)
    shock: Mapped[bool] = mapped_column(Boolean, default=False)
    accel: Mapped[float] = mapped_column(Float, default=0.0)  # м/с²
    pitch: Mapped[float] = mapped_column(Float, default=0.0)
    roll: Mapped[float] = mapped_column(Float, default=0.0)
    temp: Mapped[float | None] = mapped_column(Float)
    pressure: Mapped[float | None] = mapped_column(Float)
    boot_count: Mapped[int] = mapped_column(default=0)
