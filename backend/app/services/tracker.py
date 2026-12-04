from datetime import datetime, timezone

from sqlalchemy.exc import IntegrityError

from app.core.exceptions import ConflictError, NotFoundError, UnauthorizedError, ForbiddenError
from app.core.security import generate_device_token, hash_device_token, safe_equal
from app.models import Tracker, User, UserRole
from app.repositories.tracker import TrackerRepository
from app.schemas.tracker import ParcelOut, TrackerAdminOut
from app.services.access import ensure_access


def normalize_tracker_id(value: str) -> str:
    return value.strip().upper()


def to_admin_out(t: Tracker) -> TrackerAdminOut:
    return TrackerAdminOut(
        id=t.id,
        pin=t.pin,
        owner=t.owner.login if t.owner else None,
        created_at=t.created_at,
        bound_at=t.bound_at,
    )


class TrackerService:
    def __init__(self, trackers: TrackerRepository) -> None:
        self.trackers = trackers

    # ---------- адмін: реєстр ----------
    async def list_all(self) -> list[TrackerAdminOut]:
        return [to_admin_out(t) for t in await self.trackers.list_all()]

    async def create(self, tracker_id: str, pin: str) -> TrackerAdminOut:
        tid = normalize_tracker_id(tracker_id)
        if await self.trackers.get(tid):
            raise ConflictError("Tracker already exists")
        # Токен НЕ генерується при створенні — пристрій отримає його сам
        # через /device/claim при першому запуску (provisioning).
        tracker = Tracker(id=tid, pin=pin, device_token_hash=None)
        try:
            await self.trackers.add(tracker)
        except IntegrityError:
            raise ConflictError("Tracker already exists")
        return to_admin_out(tracker)

    async def delete(self, tracker_id: str) -> None:
        tracker = await self.trackers.get(normalize_tracker_id(tracker_id), for_update=True)
        if not tracker:
            raise NotFoundError("Tracker not found")
        if tracker.owner_id is not None:
            raise ConflictError("Tracker is bound to a client; unbind it first")
        await self.trackers.delete(tracker)

    async def rotate_device_token(self, tracker_id: str) -> str:
        tracker = await self.trackers.get(normalize_tracker_id(tracker_id), for_update=True)
        if not tracker:
            raise NotFoundError("Tracker not found")
        token = generate_device_token()
        tracker.device_token_hash = hash_device_token(token)
        await self.trackers.session.flush()
        return token

    async def claim_device(self, tracker_id: str, pin: str) -> str:
        """Provisioning: пристрій сам отримує токен за tracker_id + PIN.

        Видає новий токен (старий, якщо був, стає недійсним) — це дозволяє
        повторне спарювання після скидання NVS на пристрої.
        """
        tracker = await self.trackers.get(normalize_tracker_id(tracker_id), for_update=True)
        if not tracker:
            raise NotFoundError("Tracker not found")
        if not safe_equal(tracker.pin, pin.strip()):
            raise UnauthorizedError("Invalid tracker ID or PIN")
        token = generate_device_token()
        tracker.device_token_hash = hash_device_token(token)
        await self.trackers.session.flush()
        return token

    # ---------- клієнт: прив'язка ----------
    async def my_parcels(self, user: User) -> list[ParcelOut]:
        if user.role == UserRole.admin:
            return [ParcelOut(id=t.id, name=t.id) for t in await self.trackers.list_all()]
        return [
            ParcelOut(id=t.id, name=t.label or t.id)
            for t in await self.trackers.list_by_owner(user.id)
        ]

    async def bind(self, user: User, tracker_id: str, pin: str, name: str | None) -> ParcelOut:
        if user.role != UserRole.client:
            raise ForbiddenError("Only clients can bind trackers")
        tracker = await self.trackers.get(normalize_tracker_id(tracker_id), for_update=True)
        # Одна й та сама відповідь для "немає трекера" і "хибний PIN" — не розкриваємо реєстр
        if not tracker or not safe_equal(tracker.pin, pin.strip()):
            raise UnauthorizedError("Invalid tracker ID or PIN")
        if tracker.owner_id is not None and tracker.owner_id != user.id:
            raise ConflictError("Tracker is already connected to another account")
        if tracker.owner_id != user.id:
            tracker.owner = user
            tracker.bound_at = datetime.now(timezone.utc)
        tracker.label = (name or "").strip() or None
        return ParcelOut(id=tracker.id, name=tracker.label or tracker.id)

    async def unbind(self, user: User, tracker_id: str) -> None:
        tracker = await self.trackers.get(normalize_tracker_id(tracker_id), for_update=True)
        tracker = ensure_access(tracker, user)
        tracker.owner = None
        tracker.label = None
        tracker.bound_at = None
        tracker.alert_settings = None  # delete-orphan видалить налаштування тривог
