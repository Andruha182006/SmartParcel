from app.models import AlertSettings, User
from app.repositories.tracker import TrackerRepository
from app.schemas.alert import AlertSettingsSchema
from app.services.access import ensure_access


class AlertService:
    def __init__(self, trackers: TrackerRepository) -> None:
        self.trackers = trackers

    async def get(self, user: User, tracker_id: str) -> AlertSettingsSchema:
        tracker = ensure_access(await self.trackers.get(tracker_id.upper()), user)
        if tracker.alert_settings is None:
            return AlertSettingsSchema()  # значення за замовчуванням
        return AlertSettingsSchema.model_validate(tracker.alert_settings)

    async def save(self, user: User, tracker_id: str, data: AlertSettingsSchema) -> AlertSettingsSchema:
        tracker = ensure_access(await self.trackers.get(tracker_id.upper(), for_update=True), user)
        values = data.model_dump()
        if tracker.alert_settings is None:
            tracker.alert_settings = AlertSettings(**values)
        else:
            for key, value in values.items():
                setattr(tracker.alert_settings, key, value)
        return data
