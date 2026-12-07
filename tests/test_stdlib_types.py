"""Tests for Phase 2 stdlib primitives: Decimal, UUID, Path, datetime, date, time, timedelta."""

from __future__ import annotations

from dataclasses import dataclass
from datetime import date, datetime, time, timedelta, timezone
from decimal import Decimal
from pathlib import Path, PurePath, PurePosixPath
from uuid import UUID

import pytest

from dcast import Caster, Rule, ValidationError, cast, validate


def _assert_aligned(obj, typ, rules, expected_ok):
    caster = Caster(rules)
    assert caster.validate(obj, typ) is expected_ok
    assert validate(obj, typ, rules) is expected_ok
    if rules == Rule.NONE:
        assert validate(obj, typ) is expected_ok
    if expected_ok:
        cast(obj, typ, rules)
        caster.cast(obj, typ)
    else:
        with pytest.raises(ValidationError):
            cast(obj, typ, rules)
        with pytest.raises(ValidationError):
            caster.cast(obj, typ)


def test_decimal():
    d = Decimal("12.34")
    _assert_aligned(d, Decimal, Rule.NONE, True)
    assert cast(d, Decimal, Rule.NONE) is d
    _assert_aligned(12, Decimal, Rule.NONE, False)
    _assert_aligned("12.34", Decimal, Rule.NONE, False)

    # BASIC: int (non-bool) and trimmed str
    assert cast(42, Decimal) == Decimal(42)
    assert cast("  3.14  ", Decimal) == Decimal("3.14")
    _assert_aligned(True, Decimal, Rule.BASIC, False)
    _assert_aligned(0.1, Decimal, Rule.BASIC, False)
    _assert_aligned("not-a-decimal", Decimal, Rule.BASIC, False)
    _assert_aligned("", Decimal, Rule.BASIC, False)

    # EXTENDED: finite float via Decimal(str(x)) and bool
    assert cast(0.1, Decimal, Rule.FLOAT_TO_DECIMAL) == Decimal("0.1")
    assert cast(0.1, Decimal, Rule.EXTENDED) == Decimal("0.1")
    _assert_aligned(float("nan"), Decimal, Rule.EXTENDED, False)
    _assert_aligned(float("inf"), Decimal, Rule.EXTENDED, False)
    _assert_aligned(float("-inf"), Decimal, Rule.EXTENDED, False)

    assert cast(True, Decimal, Rule.BOOL_TO_DECIMAL) == Decimal(1)
    assert cast(False, Decimal, Rule.BOOL_TO_DECIMAL) == Decimal(0)
    _assert_aligned(True, Decimal, Rule.INT_TO_DECIMAL, False)


def test_uuid():
    raw_str = "12345678-1234-5678-1234-567812345678"
    u = UUID(raw_str)

    _assert_aligned(u, UUID, Rule.NONE, True)
    assert cast(u, UUID, Rule.NONE) is u
    _assert_aligned(raw_str, UUID, Rule.NONE, False)

    # BASIC: str and 16-byte bytes/bytearray
    assert cast(f" {raw_str} ", UUID) == u
    assert cast(u.bytes, UUID) == u
    assert cast(bytearray(u.bytes), UUID) == u
    _assert_aligned("not-a-uuid", UUID, Rule.BASIC, False)
    _assert_aligned(b"too-short", UUID, Rule.BASIC, False)
    _assert_aligned(u.int, UUID, Rule.BASIC, False)

    # EXTENDED: 128-bit non-negative int (excluding bool)
    assert cast(u.int, UUID, Rule.INT_TO_UUID) == u
    assert cast(0, UUID, Rule.EXTENDED) == UUID(int=0)
    _assert_aligned(-1, UUID, Rule.EXTENDED, False)
    _assert_aligned(1 << 128, UUID, Rule.EXTENDED, False)
    _assert_aligned(True, UUID, Rule.EXTENDED, False)


def test_path():
    p = Path("/tmp/demo.txt")
    pp = PurePosixPath("/tmp/demo.txt")

    _assert_aligned(p, Path, Rule.NONE, True)
    assert cast(p, Path, Rule.NONE) is p
    _assert_aligned("/tmp/demo.txt", Path, Rule.NONE, False)
    _assert_aligned(pp, Path, Rule.NONE, False)
    _assert_aligned(p, PurePath, Rule.NONE, True)
    _assert_aligned(pp, PurePosixPath, Rule.NONE, True)

    # BASIC: str -> Path / PurePath subclass
    assert cast("/tmp/demo.txt", Path) == p
    assert cast("/tmp/demo.txt", PurePosixPath) == pp
    _assert_aligned(123, Path, Rule.BASIC, False)


def test_datetime():
    dt = datetime(2026, 12, 4, 15, 30, 0)
    d = date(2026, 12, 4)

    _assert_aligned(dt, datetime, Rule.NONE, True)
    assert cast(dt, datetime, Rule.NONE) is dt
    _assert_aligned("2026-12-04T15:30:00", datetime, Rule.NONE, False)
    _assert_aligned(d, datetime, Rule.NONE, False)

    # BASIC: ISO-8601 str
    assert cast(" 2026-12-04T15:30:00 ", datetime) == dt
    _assert_aligned("not-a-dt", datetime, Rule.BASIC, False)
    _assert_aligned(d, datetime, Rule.BASIC, False)
    _assert_aligned(0, datetime, Rule.BASIC, False)

    # EXTENDED: date -> midnight datetime, timestamp -> UTC datetime
    assert cast(d, datetime, Rule.DATE_TO_DATETIME) == datetime(2026, 12, 4, 0, 0)
    assert cast(0, datetime, Rule.TIMESTAMP_TO_DATETIME) == datetime(
        1970, 1, 1, 0, 0, tzinfo=timezone.utc
    )
    assert cast(1.5, datetime, Rule.EXTENDED) == datetime(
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
    assert cast(d, date, Rule.NONE) is d
    _assert_aligned(dt, date, Rule.NONE, False)
    _assert_aligned(dt, date, Rule.BASIC, False)

    # BASIC: ISO-8601 str
    assert cast(" 2026-12-04 ", date) == d
    _assert_aligned("not-a-date", date, Rule.BASIC, False)

    # UNSAFE: DATETIME_TO_DATE (drops time & tz)
    _assert_aligned(dt, date, Rule.EXTENDED, False)
    assert cast(dt, date, Rule.DATETIME_TO_DATE) == d
    assert cast(dt, date, Rule.UNSAFE) == d


def test_time():
    t = time(15, 30, 45)
    dt = datetime(2026, 12, 4, 15, 30, 45)
    _assert_aligned(t, time, Rule.NONE, True)
    assert cast(t, time, Rule.NONE) is t
    _assert_aligned("15:30:45", time, Rule.NONE, False)

    assert cast(" 15:30:45 ", time) == t
    _assert_aligned("99:99:99", time, Rule.BASIC, False)

    # UNSAFE: DATETIME_TO_TIME (drops date & tz)
    _assert_aligned(dt, time, Rule.EXTENDED, False)
    assert cast(dt, time, Rule.UNSAFE) == t


def test_timedelta():
    td = timedelta(seconds=90)
    _assert_aligned(td, timedelta, Rule.NONE, True)
    assert cast(td, timedelta, Rule.NONE) is td
    _assert_aligned(90, timedelta, Rule.NONE, False)

    # BASIC: int / float seconds (excluding bool and non-finite)
    assert cast(90, timedelta) == td
    assert cast(1.5, timedelta) == timedelta(seconds=1.5)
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
    ev = cast(raw, Event)
    assert ev == Event(
        id=UUID("12345678-1234-5678-1234-567812345678"),
        amount=Decimal("19.99"),
        log_path=Path("/var/log/app.log"),
        when=datetime(2026, 12, 4, 15, 30, 0),
        day=date(2026, 12, 4),
        duration=timedelta(seconds=30),
    )
    assert validate(ev, Event) is True


def test_decimal_outbound_rules():
    # DECIMAL_TO_INT_EXACT
    assert cast(Decimal("3.0"), int, Rule.DECIMAL_TO_INT_EXACT) == 3
    assert cast(Decimal("-0.0"), int, Rule.DECIMAL_TO_INT_EXACT) == 0
    assert cast(Decimal("1e30"), int, Rule.DECIMAL_TO_INT_EXACT) == 10**30
    for bad in (Decimal("3.5"), Decimal("NaN"), Decimal("sNaN"), Decimal("Infinity")):
        with pytest.raises(ValidationError):
            cast(bad, int, Rule.DECIMAL_TO_INT_EXACT)

    # DECIMAL_TO_INT_TRUNC + precedence over EXACT
    assert cast(Decimal("3.7"), int, Rule.DECIMAL_TO_INT_TRUNC) == 3
    assert cast(Decimal("-3.7"), int, Rule.DECIMAL_TO_INT_TRUNC) == -3
    assert cast(
        Decimal("3.7"),
        int,
        Rule.DECIMAL_TO_INT_EXACT | Rule.DECIMAL_TO_INT_TRUNC,
    ) == 3
    for bad in (Decimal("NaN"), Decimal("sNaN"), Decimal("Infinity"), Decimal("-Infinity")):
        with pytest.raises(ValidationError):
            cast(bad, int, Rule.DECIMAL_TO_INT_TRUNC)

    # DECIMAL_TO_FLOAT
    assert cast(Decimal("2.5"), float, Rule.DECIMAL_TO_FLOAT) == 2.5
    assert cast(Decimal("-0"), float, Rule.DECIMAL_TO_FLOAT) == 0.0
    for bad in (
        Decimal("NaN"),
        Decimal("sNaN"),
        Decimal("Infinity"),
        Decimal("1e400"),
    ):
        with pytest.raises(ValidationError):
            cast(bad, float, Rule.DECIMAL_TO_FLOAT)

    # NUMERIC_TO_STR includes Decimal
    assert cast(Decimal("12.30"), str, Rule.NUMERIC_TO_STR) == "12.30"
    assert Caster(Rule.NUMERIC_TO_STR).validate(Decimal("12.30"), str) is True

    # NUMERIC_TO_COMPLEX & NUMERIC_TO_TIMEDELTA accept finite Decimal
    assert cast(Decimal("2.5"), complex, Rule.NUMERIC_TO_COMPLEX) == 2.5 + 0j
    assert cast(Decimal("1.5"), timedelta, Rule.NUMERIC_TO_TIMEDELTA) == timedelta(seconds=1.5)
    for bad in (Decimal("NaN"), Decimal("Infinity"), Decimal("1e400")):
        with pytest.raises(ValidationError):
            cast(bad, complex, Rule.NUMERIC_TO_COMPLEX)
        with pytest.raises(ValidationError):
            cast(bad, timedelta, Rule.NUMERIC_TO_TIMEDELTA)


def test_uuid_to_str_and_memoryview_rules():
    u = UUID("12345678-1234-5678-1234-567812345678")
    assert cast(u, str, Rule.UUID_TO_STR) == "12345678-1234-5678-1234-567812345678"
    with pytest.raises(ValidationError):
        cast(u, str, Rule.NONE)
    assert Caster(Rule.UUID_TO_STR).validate(u, str) is True

    # memoryview -> bytes / bytearray
    mv = memoryview(b"hello")
    assert cast(mv, bytes, Rule.MEMORYVIEW_TO_BYTES) == b"hello"
    assert cast(mv, bytearray, Rule.MEMORYVIEW_TO_BYTEARRAY) == bytearray(b"hello")
    assert Caster(Rule.MEMORYVIEW_TO_BYTES).validate(mv, bytes) is True
    assert Caster(Rule.MEMORYVIEW_TO_BYTEARRAY).validate(mv, bytearray) is True
    with pytest.raises(ValidationError):
        cast(mv, bytes, Rule.NONE)
    with pytest.raises(ValidationError):
        cast(mv, bytearray, Rule.NONE)

    # Released memoryview rejected cleanly
    mv.release()
    with pytest.raises(ValidationError):
        cast(mv, bytes, Rule.MEMORYVIEW_TO_BYTES)
    with pytest.raises(ValidationError):
        cast(mv, bytearray, Rule.MEMORYVIEW_TO_BYTEARRAY)


def test_datetime_to_time_and_str_to_timedelta():
    # DATETIME_TO_TIME uses x.time() (drops date & tz)
    dt = datetime(2025, 5, 1, 14, 30, 15, tzinfo=timezone.utc)
    t = cast(dt, time, Rule.DATETIME_TO_TIME)
    assert t == time(14, 30, 15)
    assert t.tzinfo is None
    with pytest.raises(ValidationError):
        cast(dt, time, Rule.NONE)
    assert Caster(Rule.DATETIME_TO_TIME).validate(dt, time) is True

    # Subclass targets for DATETIME_TO_DATE / DATETIME_TO_TIME return instances of the subclass
    class MyDate(date):
        pass

    class MyTime(time):
        pass

    sub_d = cast(dt, MyDate, Rule.DATETIME_TO_DATE)
    assert type(sub_d) is MyDate
    assert sub_d == MyDate(2025, 5, 1)
    assert Caster(Rule.DATETIME_TO_DATE).validate(dt, MyDate) is True

    dt_fold = datetime(2025, 11, 2, 1, 30, 15, 123456, fold=1, tzinfo=timezone.utc)
    sub_t = cast(dt_fold, MyTime, Rule.DATETIME_TO_TIME)
    assert type(sub_t) is MyTime
    assert sub_t == MyTime(1, 30, 15, 123456, fold=1)
    assert sub_t.fold == 1
    assert sub_t.tzinfo is None
    assert Caster(Rule.DATETIME_TO_TIME).validate(dt_fold, MyTime) is True

    # STR_TO_TIMEDELTA: ISO-8601 durations + numeric seconds strings
    assert cast("PT1H30M", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(
        hours=1, minutes=30
    )
    assert cast("  P2DT3H4M5.5S  ", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(
        days=2, hours=3, minutes=4, seconds=5.5
    )
    assert cast("-PT10S", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(seconds=-10)
    assert cast("P1W", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(weeks=1)
    assert cast("pt2,5s", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(seconds=2.5)
    assert cast("30", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(seconds=30)
    assert cast(" -1.5 ", timedelta, Rule.STR_TO_TIMEDELTA) == timedelta(seconds=-1.5)
    assert Caster(Rule.STR_TO_TIMEDELTA).validate("PT5M", timedelta) is True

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
            cast(bad, timedelta, Rule.STR_TO_TIMEDELTA)

