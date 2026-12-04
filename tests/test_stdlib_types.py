"""Tests for Phase 2 stdlib primitives: Decimal, UUID, Path, datetime, date, time, timedelta."""

from __future__ import annotations

from dataclasses import dataclass
from datetime import date, datetime, time, timedelta, timezone
from decimal import Decimal
from pathlib import Path, PurePath, PurePosixPath
from uuid import UUID

import pytest

from dcast import Caster, Rule, ValidationError, datacast, validate


def _assert_aligned(value, target, rules, expected_ok):
    caster = Caster(rules)
    assert caster.validate(value, target) is expected_ok
    if rules == Rule.NONE:
        assert validate(value, target, strict=True) is expected_ok
    if rules == Rule.BASIC:
        assert validate(value, target, strict=False) is expected_ok
    if expected_ok:
        datacast(value, target, rules)
        caster.cast(value, target)
    else:
        with pytest.raises(ValidationError):
            datacast(value, target, rules)
        with pytest.raises(ValidationError):
            caster.cast(value, target)


def test_decimal():
    d = Decimal("12.34")
    _assert_aligned(d, Decimal, Rule.NONE, True)
    assert datacast(d, Decimal, Rule.NONE) is d
    _assert_aligned(12, Decimal, Rule.NONE, False)
    _assert_aligned("12.34", Decimal, Rule.NONE, False)

    # BASIC: int (non-bool) and trimmed str
    assert datacast(42, Decimal) == Decimal(42)
    assert datacast("  3.14  ", Decimal) == Decimal("3.14")
    _assert_aligned(True, Decimal, Rule.BASIC, False)
    _assert_aligned(0.1, Decimal, Rule.BASIC, False)
    _assert_aligned("not-a-decimal", Decimal, Rule.BASIC, False)
    _assert_aligned("", Decimal, Rule.BASIC, False)

    # EXTENDED: finite float via Decimal(str(x)) and bool
    assert datacast(0.1, Decimal, Rule.DECIMAL_FROM_FLOAT) == Decimal("0.1")
    assert datacast(0.1, Decimal, Rule.EXTENDED) == Decimal("0.1")
    _assert_aligned(float("nan"), Decimal, Rule.EXTENDED, False)
    _assert_aligned(float("inf"), Decimal, Rule.EXTENDED, False)
    _assert_aligned(float("-inf"), Decimal, Rule.EXTENDED, False)

    assert datacast(True, Decimal, Rule.DECIMAL_FROM_BOOL) == Decimal(1)
    assert datacast(False, Decimal, Rule.DECIMAL_FROM_BOOL) == Decimal(0)
    _assert_aligned(True, Decimal, Rule.DECIMAL_FROM_INT, False)


def test_uuid():
    raw_str = "12345678-1234-5678-1234-567812345678"
    u = UUID(raw_str)

    _assert_aligned(u, UUID, Rule.NONE, True)
    assert datacast(u, UUID, Rule.NONE) is u
    _assert_aligned(raw_str, UUID, Rule.NONE, False)

    # BASIC: str and 16-byte bytes/bytearray
    assert datacast(f" {raw_str} ", UUID) == u
    assert datacast(u.bytes, UUID) == u
    assert datacast(bytearray(u.bytes), UUID) == u
    _assert_aligned("not-a-uuid", UUID, Rule.BASIC, False)
    _assert_aligned(b"too-short", UUID, Rule.BASIC, False)
    _assert_aligned(u.int, UUID, Rule.BASIC, False)

    # EXTENDED: 128-bit non-negative int (excluding bool)
    assert datacast(u.int, UUID, Rule.UUID_FROM_INT) == u
    assert datacast(0, UUID, Rule.EXTENDED) == UUID(int=0)
    _assert_aligned(-1, UUID, Rule.EXTENDED, False)
    _assert_aligned(1 << 128, UUID, Rule.EXTENDED, False)
    _assert_aligned(True, UUID, Rule.EXTENDED, False)


def test_path():
    p = Path("/tmp/demo.txt")
    pp = PurePosixPath("/tmp/demo.txt")

    _assert_aligned(p, Path, Rule.NONE, True)
    assert datacast(p, Path, Rule.NONE) is p
    _assert_aligned("/tmp/demo.txt", Path, Rule.NONE, False)
    _assert_aligned(pp, Path, Rule.NONE, False)
    _assert_aligned(p, PurePath, Rule.NONE, True)
    _assert_aligned(pp, PurePosixPath, Rule.NONE, True)

    # BASIC: str -> Path / PurePath subclass
    assert datacast("/tmp/demo.txt", Path) == p
    assert datacast("/tmp/demo.txt", PurePosixPath) == pp
    _assert_aligned(123, Path, Rule.BASIC, False)


def test_datetime():
    dt = datetime(2026, 12, 4, 15, 30, 0)
    d = date(2026, 12, 4)

    _assert_aligned(dt, datetime, Rule.NONE, True)
    assert datacast(dt, datetime, Rule.NONE) is dt
    _assert_aligned("2026-12-04T15:30:00", datetime, Rule.NONE, False)
    _assert_aligned(d, datetime, Rule.NONE, False)

    # BASIC: ISO-8601 str
    assert datacast(" 2026-12-04T15:30:00 ", datetime) == dt
    _assert_aligned("not-a-dt", datetime, Rule.BASIC, False)
    _assert_aligned(d, datetime, Rule.BASIC, False)
    _assert_aligned(0, datetime, Rule.BASIC, False)

    # EXTENDED: date -> midnight datetime, timestamp -> UTC datetime
    assert datacast(d, datetime, Rule.DATETIME_FROM_DATE) == datetime(2026, 12, 4, 0, 0)
    assert datacast(0, datetime, Rule.DATETIME_FROM_TIMESTAMP) == datetime(
        1970, 1, 1, 0, 0, tzinfo=timezone.utc
    )
    assert datacast(1.5, datetime, Rule.EXTENDED) == datetime(
        1970, 1, 1, 0, 0, 1, 500000, tzinfo=timezone.utc
    )
    _assert_aligned(True, datetime, Rule.EXTENDED, False)
    _assert_aligned(float("nan"), datetime, Rule.EXTENDED, False)
    _assert_aligned(float("inf"), datetime, Rule.EXTENDED, False)
    _assert_aligned(10**20, datetime, Rule.EXTENDED, False)


def test_date():
    d = date(2026, 12, 4)
    dt = datetime(2026, 12, 4, 15, 30, 0)

    # Critical invariant: datetime is NOT accepted as date in NONE or BASIC
    _assert_aligned(d, date, Rule.NONE, True)
    assert datacast(d, date, Rule.NONE) is d
    _assert_aligned(dt, date, Rule.NONE, False)
    _assert_aligned(dt, date, Rule.BASIC, False)

    # BASIC: ISO-8601 str
    assert datacast(" 2026-12-04 ", date) == d
    _assert_aligned("not-a-date", date, Rule.BASIC, False)

    # UNSAFE: DATE_FROM_DATETIME (drops time & tz)
    _assert_aligned(dt, date, Rule.EXTENDED, False)
    assert datacast(dt, date, Rule.DATE_FROM_DATETIME) == d
    assert datacast(dt, date, Rule.UNSAFE) == d


def test_time():
    t = time(15, 30, 45)
    dt = datetime(2026, 12, 4, 15, 30, 45)
    _assert_aligned(t, time, Rule.NONE, True)
    assert datacast(t, time, Rule.NONE) is t
    _assert_aligned("15:30:45", time, Rule.NONE, False)

    assert datacast(" 15:30:45 ", time) == t
    _assert_aligned("99:99:99", time, Rule.BASIC, False)

    # UNSAFE: TIME_FROM_DATETIME (drops date & tz)
    _assert_aligned(dt, time, Rule.EXTENDED, False)
    assert datacast(dt, time, Rule.UNSAFE) == t


def test_timedelta():
    td = timedelta(seconds=90)
    _assert_aligned(td, timedelta, Rule.NONE, True)
    assert datacast(td, timedelta, Rule.NONE) is td
    _assert_aligned(90, timedelta, Rule.NONE, False)

    # BASIC: int / float seconds (excluding bool and non-finite)
    assert datacast(90, timedelta) == td
    assert datacast(1.5, timedelta) == timedelta(seconds=1.5)
    _assert_aligned(True, timedelta, Rule.BASIC, False)
    _assert_aligned(True, timedelta, Rule.ALL, False)
    _assert_aligned(float("nan"), timedelta, Rule.BASIC, False)
    _assert_aligned(float("inf"), timedelta, Rule.BASIC, False)
    _assert_aligned(10**20, timedelta, Rule.BASIC, False)


def test_stdlib_in_dataclass():
    @dataclass
    class Event:
        id: UUID
        amount: Decimal
        log_path: Path
        when: datetime
        day: date
        duration: timedelta

    raw = {
        "id": "12345678-1234-5678-1234-567812345678",
        "amount": "19.99",
        "log_path": "/var/log/app.log",
        "when": "2026-12-04T15:30:00",
        "day": "2026-12-04",
        "duration": 30,
    }
    ev = datacast(raw, Event)
    assert ev == Event(
        id=UUID("12345678-1234-5678-1234-567812345678"),
        amount=Decimal("19.99"),
        log_path=Path("/var/log/app.log"),
        when=datetime(2026, 12, 4, 15, 30, 0),
        day=date(2026, 12, 4),
        duration=timedelta(seconds=30),
    )
    assert validate(ev, Event, strict=True) is True


def test_decimal_outbound_rules():
    # INT_FROM_DECIMAL_EXACT
    assert datacast(Decimal("3.0"), int, Rule.INT_FROM_DECIMAL_EXACT) == 3
    assert datacast(Decimal("-0.0"), int, Rule.INT_FROM_DECIMAL_EXACT) == 0
    assert datacast(Decimal("1e30"), int, Rule.INT_FROM_DECIMAL_EXACT) == 10**30
    for bad in (Decimal("3.5"), Decimal("NaN"), Decimal("sNaN"), Decimal("Infinity")):
        with pytest.raises(ValidationError):
            datacast(bad, int, Rule.INT_FROM_DECIMAL_EXACT)

    # INT_FROM_DECIMAL_TRUNC + precedence over EXACT
    assert datacast(Decimal("3.7"), int, Rule.INT_FROM_DECIMAL_TRUNC) == 3
    assert datacast(Decimal("-3.7"), int, Rule.INT_FROM_DECIMAL_TRUNC) == -3
    assert datacast(
        Decimal("3.7"),
        int,
        Rule.INT_FROM_DECIMAL_EXACT | Rule.INT_FROM_DECIMAL_TRUNC,
    ) == 3
    for bad in (Decimal("NaN"), Decimal("sNaN"), Decimal("Infinity"), Decimal("-Infinity")):
        with pytest.raises(ValidationError):
            datacast(bad, int, Rule.INT_FROM_DECIMAL_TRUNC)

    # FLOAT_FROM_DECIMAL
    assert datacast(Decimal("2.5"), float, Rule.FLOAT_FROM_DECIMAL) == 2.5
    assert datacast(Decimal("-0"), float, Rule.FLOAT_FROM_DECIMAL) == 0.0
    for bad in (
        Decimal("NaN"),
        Decimal("sNaN"),
        Decimal("Infinity"),
        Decimal("1e400"),
    ):
        with pytest.raises(ValidationError):
            datacast(bad, float, Rule.FLOAT_FROM_DECIMAL)

    # STR_FROM_NUMERIC includes Decimal
    assert datacast(Decimal("12.30"), str, Rule.STR_FROM_NUMERIC) == "12.30"
    assert Caster(Rule.STR_FROM_NUMERIC).validate(Decimal("12.30"), str) is True

    # COMPLEX_FROM_NUMERIC & TIMEDELTA_FROM_NUMERIC accept finite Decimal
    assert datacast(Decimal("2.5"), complex, Rule.COMPLEX_FROM_NUMERIC) == 2.5 + 0j
    assert datacast(Decimal("1.5"), timedelta, Rule.TIMEDELTA_FROM_NUMERIC) == timedelta(seconds=1.5)
    for bad in (Decimal("NaN"), Decimal("Infinity"), Decimal("1e400")):
        with pytest.raises(ValidationError):
            datacast(bad, complex, Rule.COMPLEX_FROM_NUMERIC)
        with pytest.raises(ValidationError):
            datacast(bad, timedelta, Rule.TIMEDELTA_FROM_NUMERIC)


def test_str_from_uuid_and_memoryview_rules():
    u = UUID("12345678-1234-5678-1234-567812345678")
    assert datacast(u, str, Rule.STR_FROM_UUID) == "12345678-1234-5678-1234-567812345678"
    with pytest.raises(ValidationError):
        datacast(u, str, Rule.NONE)
    assert Caster(Rule.STR_FROM_UUID).validate(u, str) is True

    # memoryview -> bytes / bytearray
    mv = memoryview(b"hello")
    assert datacast(mv, bytes, Rule.BYTES_FROM_MEMORYVIEW) == b"hello"
    assert datacast(mv, bytearray, Rule.BYTEARRAY_FROM_MEMORYVIEW) == bytearray(b"hello")
    assert Caster(Rule.BYTES_FROM_MEMORYVIEW).validate(mv, bytes) is True
    assert Caster(Rule.BYTEARRAY_FROM_MEMORYVIEW).validate(mv, bytearray) is True
    with pytest.raises(ValidationError):
        datacast(mv, bytes, Rule.NONE)
    with pytest.raises(ValidationError):
        datacast(mv, bytearray, Rule.NONE)

    # Released memoryview rejected cleanly
    mv.release()
    with pytest.raises(ValidationError):
        datacast(mv, bytes, Rule.BYTES_FROM_MEMORYVIEW)
    with pytest.raises(ValidationError):
        datacast(mv, bytearray, Rule.BYTEARRAY_FROM_MEMORYVIEW)


def test_time_from_datetime_and_timedelta_from_str():
    # TIME_FROM_DATETIME uses x.time() (drops date & tz)
    dt = datetime(2025, 5, 1, 14, 30, 15, tzinfo=timezone.utc)
    t = datacast(dt, time, Rule.TIME_FROM_DATETIME)
    assert t == time(14, 30, 15)
    assert t.tzinfo is None
    with pytest.raises(ValidationError):
        datacast(dt, time, Rule.NONE)
    assert Caster(Rule.TIME_FROM_DATETIME).validate(dt, time) is True

    # TIMEDELTA_FROM_STR: ISO-8601 durations + numeric seconds strings
    assert datacast("PT1H30M", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(
        hours=1, minutes=30
    )
    assert datacast("  P2DT3H4M5.5S  ", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(
        days=2, hours=3, minutes=4, seconds=5.5
    )
    assert datacast("-PT10S", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(seconds=-10)
    assert datacast("P1W", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(weeks=1)
    assert datacast("pt2,5s", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(seconds=2.5)
    assert datacast("30", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(seconds=30)
    assert datacast(" -1.5 ", timedelta, Rule.TIMEDELTA_FROM_STR) == timedelta(seconds=-1.5)
    assert Caster(Rule.TIMEDELTA_FROM_STR).validate("PT5M", timedelta) is True

    for bad in (
        "",
        "   ",
        "P",
        "PT",
        "-P",
        "P1Y",
        "P1M",
        "PT1M1H",
        "PT1S1S",
        "PT1.S",
        "nan",
        "inf",
        "-inf",
        "not-a-duration",
    ):
        with pytest.raises(ValidationError):
            datacast(bad, timedelta, Rule.TIMEDELTA_FROM_STR)

