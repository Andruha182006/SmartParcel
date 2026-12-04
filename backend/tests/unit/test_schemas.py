"""Unit-тести Pydantic-схем: валідація телеметрії таі payload'ів пристрою.

Без БД і без HTTP — швидкі, ловлять регресії контракту API.
"""

from datetime import datetime, timedelta, timezone

import pytest
from pydantic import ValidationError

from app.schemas.record import DeviceIngest, DiagnosticsIn, RecordIn


class TestRecordIn:
    def test_minimal_record_is_valid(self):
        r = RecordIn()
        assert r.time is not None and r.lat is None and r.speed == 0

    def test_naive_time_is_treated_as_utc(self):
        r = RecordIn(time=datetime(2026, 12, 3, 18, 0, 0))
        assert r.time.tzinfo == timezone.utc
        assert r.time.hour == 18

    def test_explicit_offset_converted_to_utc(self):
        r = RecordIn(time="2026-12-03T20:00:00+02:00")
        assert r.time.hour == 18  # UTC

    @pytest.mark.parametrize(
        "minutes_ahead",
        [11, 30, 1440],
    )
    def test_future_time_is_rejected(self, minutes_ahead):
        future = datetime.now(timezone.utc) + timedelta(minutes=minutes_ahead)
        with pytest.raises(ValidationError) as e:
            RecordIn(time=future)
        assert "time is in the future" in str(e.value)

    def test_time_slightly_in_past_ok(self):
        past = datetime.now(timezone.utc) - timedelta(minutes=5)
        assert RecordIn(time=past).time is not None

    @pytest.mark.parametrize("lat", [90.0, -90.0, 0.0, 49.825])
    def test_lat_boundaries_ok(self, lat):
        assert RecordIn(lat=lat).lat == lat

    @pytest.mark.parametrize("lat", [90.5, -91.0, 1000.0])
    def test_lat_out_of_range(self, lat):
        with pytest.raises(ValidationError):
            RecordIn(lat=lat)

    @pytest.mark.parametrize("lng", [180.0, -180.0, 24.011])
    def test_lng_boundaries_ok(self, lng):
        assert RecordIn(lng=lng).lng == lng

    @pytest.mark.parametrize("lng", [181.0, -180.5])
    def test_lng_out_of_range(self, lng):
        with pytest.raises(ValidationError):
            RecordIn(lng=lng)

    @pytest.mark.parametrize("speed", [0, 500.0])
    def test_speed_boundaries_ok(self, speed):
        assert RecordIn(speed=speed).speed == speed

    @pytest.mark.parametrize("speed", [-1, 500.1])
    def test_speed_out_of_range(self, speed):
        with pytest.raises(ValidationError):
            RecordIn(speed=speed)

    @pytest.mark.parametrize("accel", [0, 500.0])
    def test_accel_boundaries_ok(self, accel):
        assert RecordIn(accel=accel).accel == accel

    def test_accel_negative_rejected(self):
        with pytest.raises(ValidationError):
            RecordIn(accel=-0.1)

    @pytest.mark.parametrize("angle", [-180.0, 0.0, 180.0])
    def test_pitch_roll_boundaries_ok(self, angle):
        r = RecordIn(pitch=angle, roll=angle)
        assert r.pitch == angle and r.roll == angle

    @pytest.mark.parametrize("angle", [180.5, -200.0])
    def test_pitch_roll_out_of_range(self, angle):
        with pytest.raises(ValidationError):
            RecordIn(pitch=angle)

    @pytest.mark.parametrize("pressure", [300.0, 1100.0])
    def test_pressure_boundaries_ok(self, pressure):
        assert RecordIn(pressure=pressure).pressure == pressure

    def test_pressure_too_low_rejected(self):
        with pytest.raises(ValidationError):
            RecordIn(pressure=299.9)

    def test_boot_count_negative_rejected(self):
        with pytest.raises(ValidationError):
            RecordIn(boot_count=-1)


class TestDeviceIngest:
    @staticmethod
    def rec(**kw):
        base = {"time": "2026-12-03T18:00:00Z"}
        base.update(kw)
        return RecordIn(**base)

    def test_empty_records_rejected(self):
        with pytest.raises(ValidationError):
            DeviceIngest(records=[])

    def test_single_record_ok(self):
        d = DeviceIngest(records=[self.rec()])
        assert len(d.records) == 1 and d.diagnostics is None

    def test_100_records_ok(self):
        d = DeviceIngest(records=[self.rec(time=f"2026-12-03T18:{i // 60:02d}:{i % 60:02d}Z") for i in range(100)])
        assert len(d.records) == 100

    def test_101_records_rejected(self):
        with pytest.raises(ValidationError):
            DeviceIngest(
                records=[self.rec(time=f"2026-12-03T18:{i // 60:02d}:{i % 60:02d}Z") for i in range(101)]
            )

    def test_diagnostics_defaults_zero(self):
        d = DeviceIngest(records=[self.rec()], diagnostics={"bmp": 101, "mpu": 0})
        assert d.diagnostics.bmp == 101 and d.diagnostics.gps == 0

    @pytest.mark.parametrize("field", ["bmp", "mpu", "gps", "spiffs"])
    def test_diagnostics_negative_rejected(self, field):
        with pytest.raises(ValidationError):
            DiagnosticsIn(**{field: -1})