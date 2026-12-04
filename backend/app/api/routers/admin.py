from fastapi import APIRouter, Depends, Response

from app.api.deps import get_telemetry_service, get_tracker_service, require_admin
from app.models import User
from app.schemas.tracker import OverviewItem, TrackerAdminOut, TrackerCreate
from app.services.telemetry import TelemetryService
from app.services.tracker import TrackerService

router = APIRouter(prefix="/admin", tags=["admin"], dependencies=[Depends(require_admin)])


@router.get("/trackers", response_model=list[TrackerAdminOut])
async def list_trackers(svc: TrackerService = Depends(get_tracker_service)):
    return await svc.list_all()


@router.post("/trackers", response_model=TrackerAdminOut, status_code=201)
async def create_tracker(data: TrackerCreate, svc: TrackerService = Depends(get_tracker_service)):
    return await svc.create(data.id, data.pin)


@router.delete("/trackers/{tracker_id}", status_code=204)
async def delete_tracker(tracker_id: str, svc: TrackerService = Depends(get_tracker_service)):
    await svc.delete(tracker_id)
    return Response(status_code=204)


@router.post("/trackers/{tracker_id}/unbind", status_code=204)
async def force_unbind(
    tracker_id: str,
    admin: User = Depends(require_admin),
    svc: TrackerService = Depends(get_tracker_service),
):
    await svc.unbind(admin, tracker_id)
    return Response(status_code=204)


@router.post("/trackers/{tracker_id}/device-token")
async def rotate_device_token(tracker_id: str, svc: TrackerService = Depends(get_tracker_service)):
    """Випускає новий токен для прошивки (старий перестає діяти). Показується один раз."""
    return {"device_token": await svc.rotate_device_token(tracker_id)}


@router.get("/overview", response_model=list[OverviewItem])
async def overview(svc: TelemetryService = Depends(get_telemetry_service)):
    return await svc.overview()
