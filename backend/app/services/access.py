from app.core.exceptions import NotFoundError
from app.models import Tracker, User, UserRole


def ensure_access(tracker: Tracker | None, user: User) -> Tracker:
    """Адмін бачить усе; клієнт — лише свої трекери.
    Для чужого трекера повертаємо 404, щоб не розкривати факт його існування."""
    if tracker is None:
        raise NotFoundError("Tracker not found")
    if user.role == UserRole.admin or tracker.owner_id == user.id:
        return tracker
    raise NotFoundError("Tracker not found")
