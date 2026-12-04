from datetime import datetime

from sqlalchemy import func, select
from sqlalchemy.dialects.postgresql import insert as pg_insert
from sqlalchemy.ext.asyncio import AsyncSession

from app.models import Record


class RecordRepository:
    def __init__(self, session: AsyncSession) -> None:
        self.session = session

    async def list_for_tracker(
        self, tracker_id: str, *, since: datetime | None, limit: int
    ) -> list[Record]:
        """Останні `limit` записів, повертаються від старого до нового."""
        stmt = select(Record).where(Record.tracker_id == tracker_id)
        if since is not None:
            stmt = stmt.where(Record.time >= since)
        stmt = stmt.order_by(Record.time.desc()).limit(limit)
        rows = (await self.session.execute(stmt)).scalars().all()
        return list(reversed(rows))

    async def latest(self, tracker_id: str) -> Record | None:
        stmt = (
            select(Record)
            .where(Record.tracker_id == tracker_id)
            .order_by(Record.time.desc())
            .limit(1)
        )
        return (await self.session.execute(stmt)).scalar_one_or_none()

    async def bulk_insert(self, tracker_id: str, rows: list[dict]) -> int:
        """Повертає кількість реально вставлених рядків (дублікати ігноруються)."""
        values = [{**r, "tracker_id": tracker_id} for r in rows]
        stmt = (
            pg_insert(Record)
            .values(values)
            .on_conflict_do_nothing(index_elements=["tracker_id", "time"])
        )
        result = await self.session.execute(stmt)
        return result.rowcount or 0

    async def latest_for_trackers(self, tracker_ids: list[str]) -> dict[str, Record]:
        """Останній запис кожного трекера одним запитом (DISTINCT ON)."""
        if not tracker_ids:
            return {}
        stmt = (
            select(Record)
            .where(Record.tracker_id.in_(tracker_ids))
            .distinct(Record.tracker_id)
            .order_by(Record.tracker_id, Record.time.desc())
        )
        rows = (await self.session.execute(stmt)).scalars().all()
        return {r.tracker_id: r for r in rows}

    async def shock_counts_since(self, tracker_ids: list[str], since: datetime) -> dict[str, int]:
        if not tracker_ids:
            return {}
        stmt = (
            select(Record.tracker_id, func.count())
            .where(
                Record.tracker_id.in_(tracker_ids),
                Record.time >= since,
                Record.shock.is_(True),
            )
            .group_by(Record.tracker_id)
        )
        return {tid: cnt for tid, cnt in (await self.session.execute(stmt)).all()}
