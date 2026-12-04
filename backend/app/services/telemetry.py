from datetime import datetime, timedelta, timezone

from app.core.config import Settings
from app.core.exceptions import ForbiddenError, UnauthorizedError
from app.core.security import hash_device_token, safe_equal
from app.models import Tracker, TrackerDiagnostics, User
from app.repositories.record import RecordRepository
from app.repositories.tracker import TrackerRepository
from app.schemas.alert import AlertSettingsSchema
from app.schemas.record import (
    DeviceIngest,
    DeviceIngestResult,
    DiagnosticsOut,
    RecordOut,
)
from app.schemas.tracker import OverviewItem
from app.services.access import ensure_access
from app.services.tracker import normalize_tracker_id, to_admin_out

DIAG_TITLES = {"bmp": "BMP280", "mpu": "MPU6050", "gps": "NEO-6M GPS", "spiffs": "SPIFFS"}
WARN_CODES = {301, 402}  # коди-попередження; решта ненульових — помилки


def _level(code: int) -> str:
    if code == 0:
        return "OK"
    return "WARN" if code in WARN_CODES else "ERR"


class TelemetryService:
    def __init__(self, trackers: TrackerRepository, records: RecordRepository, settings: Settings) -> None:
        self.trackers = trackers
        self.records = records
        self.settings = settings

    # ---------- читання (клієнт/адмін) ----------
    async def get_records(self, user: User, tracker_id: str, limit: int | None) -> list[RecordOut]:
        tracker = ensure_access(await self.trackers.get(normalize_tracker_id(tracker_id)), user)
        limit = min(limit or 500, self.settings.records_max_limit)
        # Клієнт бачить лише дані з моменту прив'язки (історія попереднього власника прихована)
        since = None if user.role.value == "admin" else tracker.bound_at
        rows = await self.records.list_for_tracker(tracker.id, since=since, limit=limit)
        return [RecordOut.model_validate(r) for r in rows]

    async def get_diagnostics(self, user: User, tracker_id: str) -> DiagnosticsOut:
        tracker = ensure_access(await self.trackers.get(normalize_tracker_id(tracker_id)), user)
        if tracker.diagnostics is None:
            return DiagnosticsOut()
        return DiagnosticsOut.model_validate(tracker.diagnostics)

    async def run_test(self, user: User, tracker_id: str, test_type: str) -> list[str]:
        tracker = ensure_access(await self.trackers.get(normalize_tracker_id(tracker_id)), user)

        if test_type == "ping":
            last = await self.records.latest(tracker.id)
            if last is None:
                return [f"Зв'язок з {tracker.id}: записів ще немає"]
            age = max(0, int((datetime.now(timezone.utc) - last.time).total_seconds()))
            state = "OK" if age <= 15 * 60 else "немає зв'язку"
            return [f"Зв'язок з {tracker.id}: {state} (останній запис {age} с тому)"]

        if test_type == "sensors":
            diag = await self.get_diagnostics(user, tracker_id)
            return [
                f"{DIAG_TITLES[k]}: код {getattr(diag, k)} — {_level(getattr(diag, k))}"
                for k in DIAG_TITLES
            ]

        # simulate — вставляє тестовий удар; лише якщо явно ввімкнено
        if not self.settings.enable_simulation:
            raise ForbiddenError("Simulation is disabled")
        last = await self.records.latest(tracker.id)
        base = RecordOut.model_validate(last).model_dump() if last else {}
        base.update(time=datetime.now(timezone.utc), shock=True, accel=31.5)
        await self.records.bulk_insert(tracker.id, [base])
        return ["Симуляція удару", "Тестовий запис додано"]

    # ---------- запис (пристрій) ----------
    async def authenticate_device(self, tracker_id: str, token: str) -> Tracker:
        tracker = await self.trackers.get(normalize_tracker_id(tracker_id), for_update=True)
        if not tracker or tracker.device_token_hash is None:
            raise UnauthorizedError("Invalid device credentials")
        if not safe_equal(tracker.device_token_hash, hash_device_token(token)):
            raise UnauthorizedError("Invalid device credentials")
        return tracker

    async def ingest(self, tracker_id: str, token: str, payload: DeviceIngest) -> DeviceIngestResult:
        tracker = await self.authenticate_device(tracker_id, token)
        rows = [r.model_dump() for r in payload.records]
        inserted = await self.records.bulk_insert(tracker.id, rows)

        if payload.diagnostics is not None:
            values = payload.diagnostics.model_dump()
            if tracker.diagnostics is None:
                tracker.diagnostics = TrackerDiagnostics(**values)
            else:
                for key, value in values.items():
                    setattr(tracker.diagnostics, key, value)
                tracker.diagnostics.updated_at = datetime.now(timezone.utc)

        return DeviceIngestResult(accepted=inserted, duplicates=len(rows) - inserted)

    # ---------- адмін: зведення без N+1 ----------
    async def overview(self) -> list[OverviewItem]:
        trackers = await self.trackers.list_all()
        ids = [t.id for t in trackers]
        since = datetime.now(timezone.utc) - timedelta(hours=24)
        latest = await self.records.latest_for_trackers(ids)
        shocks = await self.records.shock_counts_since(ids, since)

        items: list[OverviewItem] = []
        for t in trackers:
            last = latest.get(t.id)
            items.append(
                OverviewItem(
                    tracker=to_admin_out(t),
                    last_record=RecordOut.model_validate(last) if last else None,
                    shocks_24h=shocks.get(t.id, 0),
                    diagnostics=DiagnosticsOut.model_validate(t.diagnostics) if t.diagnostics else None,
                    alert_settings=(
                        AlertSettingsSchema.model_validate(t.alert_settings) if t.alert_settings else None
                    ),
                )
            )
        return items
