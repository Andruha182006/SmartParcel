from fastapi import APIRouter, Depends, Query, Response

from app.api.deps import (
    get_alert_service,
    get_current_user,
    get_telemetry_service,
    get_tracker_service,
    require_client,
)
from app.models import User
from app.schemas.alert import AlertSettingsSchema
from app.schemas.record import DiagnosticsOut, RecordOut, TestRequest, TestResponse
from app.schemas.tracker import BindRequest, ParcelOut
from app.services.alert import AlertService
from app.services.telemetry import TelemetryService
from app.services.tracker import TrackerService

router = APIRouter(prefix="/parcels", tags=["parcels"])


@router.get("", response_model=list[ParcelOut])
async def my_parcels(user: User = Depends(get_current_user), svc: TrackerService = Depends(get_tracker_service)):
    return await svc.my_parcels(user)


@router.post("", response_model=ParcelOut, status_code=201)
async def bind_parcel(
    data: BindRequest,
    user: User = Depends(require_client),
    svc: TrackerService = Depends(get_tracker_service),
):
    return await svc.bind(user, data.tracker_id, data.pin, data.name)


@router.delete("/{tracker_id}", status_code=204)
async def unbind_parcel(
    tracker_id: str,
    user: User = Depends(get_current_user),
    svc: TrackerService = Depends(get_tracker_service),
):
    await svc.unbind(user, tracker_id)
    return Response(status_code=204)


@router.get("/{tracker_id}/records", response_model=list[RecordOut])
async def records(
    tracker_id: str,
    limit: int | None = Query(None, ge=1, le=1000),
    user: User = Depends(get_current_user),
    svc: TelemetryService = Depends(get_telemetry_service),
):
    return await svc.get_records(user, tracker_id, limit)


@router.get("/{tracker_id}/diagnostics", response_model=DiagnosticsOut)
async def diagnostics(
    tracker_id: str,
    user: User = Depends(get_current_user),
    svc: TelemetryService = Depends(get_telemetry_service),
):
    return await svc.get_diagnostics(user, tracker_id)


@router.post("/{tracker_id}/test", response_model=TestResponse)
async def run_test(
    tracker_id: str,
    data: TestRequest,
    user: User = Depends(get_current_user),
    svc: TelemetryService = Depends(get_telemetry_service),
):
    return TestResponse(log=await svc.run_test(user, tracker_id, data.type))


@router.get("/{tracker_id}/alerts", response_model=AlertSettingsSchema)
async def get_alerts(
    tracker_id: str,
    user: User = Depends(get_current_user),
    svc: AlertService = Depends(get_alert_service),
):
    return await svc.get(user, tracker_id)


@router.put("/{tracker_id}/alerts", response_model=AlertSettingsSchema)
async def save_alerts(
    tracker_id: str,
    data: AlertSettingsSchema,
    user: User = Depends(get_current_user),
    svc: AlertService = Depends(get_alert_service),
):
    return await svc.save(user, tracker_id, data)
