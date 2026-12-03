"""Tests for dcast.cast."""

from __future__ import annotations

from dataclasses import dataclass, field
from types import MappingProxyType
from typing import Any, Optional

import pytest

import dcast


@dataclass
class Point:
    x: int
    y: int = 0


@dataclass
class KwPoint:
    x: int
    y: int = field(kw_only=True)


@dataclass
class Node:
    value: int
    children: list[Node] = field(default_factory=list)


def test_primitives_strict():
    assert dcast.cast(None, None) is None
    assert dcast.cast(True, bool) is True
    assert dcast.cast(42, int) == 42
    assert dcast.cast(3.14, float) == 3.14
    assert dcast.cast("hi", str) == "hi"
    sentinel = object()
    assert dcast.cast(sentinel, Any) is sentinel

    assert issubclass(dcast.ValidationError, ValueError)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("123", int)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(True, int)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(1, float)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(1, bool)


def test_primitives_non_strict():
    assert dcast.cast("123", int, strict=False) == 123
    assert dcast.cast(True, int, strict=False) == 1
    assert dcast.cast(4.0, int, strict=False) == 4
    with pytest.raises(dcast.ValidationError):
        dcast.cast(4.5, int, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("abc", int, strict=False)

    assert dcast.cast(1, bool, strict=False) is True
    assert dcast.cast(0, bool, strict=False) is False
    assert dcast.cast(" True ", bool, strict=False) is True
    assert dcast.cast("false", bool, strict=False) is False
    with pytest.raises(dcast.ValidationError):
        dcast.cast(2, bool, strict=False)

    assert dcast.cast(42, float, strict=False) == 42.0
    assert dcast.cast("3.5", float, strict=False) == 3.5
    with pytest.raises(dcast.ValidationError):
        dcast.cast(True, float, strict=False)

    assert dcast.cast(123, str, strict=False) == "123"
    assert dcast.cast(b"hello", str, strict=False) == "hello"
    assert dcast.cast(bytearray(b"caf\xc3\xa9"), str, strict=False) == "café"
    with pytest.raises(dcast.ValidationError):
        dcast.cast(b"\xff\xfe", str, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(bytearray(b"\xff"), str, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(b"hello", str)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(None, str, strict=False)


def test_cast_default():
    assert dcast.cast("abc", int, default=0) == 0
    assert dcast.cast("abc", int, strict=False, default=None) is None
    assert dcast.cast(42, int, default=0) == 42
    assert dcast.cast("42", int, strict=False, default=0) == 42
    assert dcast.cast(None, str, strict=False, default="fallback") == "fallback"
    assert dcast.cast({"y": 2}, Point, default=None) is None

    # default must be keyword-only
    with pytest.raises(TypeError):
        dcast.cast("abc", int, False, 0)  # type: ignore[misc]

    # Invalid target still raises TypeError even when default is provided
    with pytest.raises(TypeError):
        dcast.cast(1, set[int], default=None)


def test_containers_and_unions():
    raw = [1, 2, 3]
    out = dcast.cast(raw, list[int])
    assert out == [1, 2, 3]
    assert out is not raw

    assert dcast.cast(("1", "2"), list[int], strict=False) == [1, 2]
    assert dcast.cast({1: ["10", None]}, dict[str, list[Optional[int]]], strict=False) == {
        "1": [10, None]
    }

    # Strict pass runs first in unions, so int stays int even when str is listed first.
    assert dcast.cast(42, str | int, strict=False) == 42
    assert type(dcast.cast(42, str | int, strict=False)) is int
    assert dcast.cast("42", int | str, strict=False) == "42"
    assert dcast.cast(3.0, int | None, strict=False) == 3

    with pytest.raises(dcast.ValidationError):
        dcast.cast({"a": "bad"}, dict[str, int], strict=False)


def test_unsupported_target():
    with pytest.raises(TypeError):
        dcast.cast(1, set[int])


def test_dataclass_mapping_and_instance():
    assert dcast.cast({"x": 1, "y": 2}, Point) == Point(1, 2)
    assert dcast.cast({"x": 5}, Point) == Point(5, 0)
    assert dcast.cast({"x": "5", "y": "6"}, Point, strict=False) == Point(5, 6)
    assert dcast.cast(MappingProxyType({"x": 3, "y": 4}), Point) == Point(3, 4)

    with pytest.raises(dcast.ValidationError):
        dcast.cast({"y": 2}, Point)
    with pytest.raises(dcast.ValidationError):
        dcast.cast({"x": "1"}, Point)

    # Valid instance returned directly; dirty instance coerced in non-strict mode
    p = Point(1, 2)
    assert dcast.cast(p, Point) is p
    dirty = Point("1", "2")  # type: ignore[arg-type]
    assert dcast.cast(dirty, Point, strict=False) == Point(1, 2)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(dirty, Point)


def test_dataclass_sequence_and_recursive():
    assert dcast.cast([1, 2], Point, strict=False) == Point(1, 2)
    assert dcast.cast(("7",), Point, strict=False) == Point(7, 0)

    with pytest.raises(dcast.ValidationError):
        dcast.cast([1, 2], Point)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([1, 2, 3], Point, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("12", Point, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([1], KwPoint, strict=False)

    # Recursive dataclass + fresh default_factory per instance
    a = dcast.cast({"value": 1, "children": [{"value": "2"}]}, Node, strict=False)
    b = dcast.cast({"value": 10}, Node)
    assert a == Node(1, [Node(2, [])])
    assert b == Node(10, [])
    assert a.children is not b.children


def test_caster():
    lax = dcast.Caster(strict=False)
    assert repr(lax) == "Caster(strict=False)"
    assert lax.validate("42", int) is True
    assert lax.cast(["1", "2"], Point) == Point(1, 2)

    # Per-call override
    assert lax.validate("42", int, strict=True) is False
    with pytest.raises(dcast.ValidationError):
        lax.cast("42", int, strict=True)

    strict_caster = dcast.Caster()
    assert strict_caster.strict is True
    assert strict_caster.validate("42", int) is False
    assert strict_caster.cast("42", int, strict=False) == 42

    # default support on Caster.cast
    assert lax.cast("nope", int, default=-1) == -1
    assert lax.cast("nope", int, default=None) is None
    assert lax.cast("42", int, strict=True, default=0) == 0
    assert strict_caster.cast("42", int, default=None) is None
    with pytest.raises(TypeError):
        lax.cast(1, set[int], default=None)
