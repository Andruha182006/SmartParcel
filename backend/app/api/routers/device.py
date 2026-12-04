from fastapi import APIRouter, Depends, Header, Request

from app.api.deps import get_telemetry_service, get_tracker_service
from app.core.rate_limit import claim_limiter
from app.schemas.device import DeviceClaimIn, DeviceClaimOut
from app.schemas.record import DeviceIngest, DeviceIngestResult
from app.services.telemetry import TelemetryService
from app.services.tracker import TrackerService

router = APIRouter(prefix="/device", tags=["device"])


@router.post("/records", response_model=DeviceIngestResult, status_code=201)
async def ingest(
    payload: DeviceIngest,
    x_tracker_id: str = Header(...),
    x_device_token: str = Header(...),
    svc: TelemetryService = Depends(get_telemetry_service),
):
    """Ендпоінт для прошивки ESP32. Автентифікація — заголовки X-Tracker-Id + X-Device-Token."""
    return await svc.ingest(x_tracker_id, x_device_token, payload)


@router.post("/claim", response_model=DeviceClaimOut, status_code=201)
async def claim(
    payload: DeviceClaimIn,
    x_tracker_id: str = Header(...),
    svc: TrackerService = Depends(get_tracker_service),
):
    """Provisioning: пристрій сам отримує токен за tracker_id + PIN.

    Видає новий токен (старий стає недійсним) — дозволяє повторне
    спарювання після скидання NVS на пристрої.
    Rate-limited: 5 спроб на трекер за 15 хвилин.
    """
    claim_limiter.check(x_tracker_id.strip().upper())
    token = await svc.claim_device(x_tracker_id, payload.pin)
    return DeviceClaimOut(device_token=token)
