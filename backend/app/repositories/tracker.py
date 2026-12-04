from sqlalchemy import select
from sqlalchemy.ext.asyncio import AsyncSession

from app.models import Tracker


class TrackerRepository:
    def __init__(self, session: AsyncSession) -> None:
        self.session = session

    async def get(self, tracker_id: str, *, for_update: bool = False) -> Tracker | None:
        stmt = select(Tracker).where(Tracker.id == tracker_id)
        if for_update:
            # Блокуємо рядок: прив'язка/відв'язка/ingest одного трекера виконуються послідовно
            stmt = stmt.with_for_update()
        return (await self.session.execute(stmt)).scalar_one_or_none()

    async def list_all(self) -> list[Tracker]:
        res = await self.session.execute(select(Tracker).order_by(Tracker.id))
        return list(res.scalars().all())

    async def list_by_owner(self, owner_id: int) -> list[Tracker]:
        res = await self.session.execute(
            select(Tracker).where(Tracker.owner_id == owner_id).order_by(Tracker.bound_at)
        )
        return list(res.scalars().all())

    async def add(self, tracker: Tracker) -> Tracker:
        self.session.add(tracker)
        await self.session.flush()
        return tracker

    async def delete(self, tracker: Tracker) -> None:
        await self.session.delete(tracker)
        await self.session.flush()
