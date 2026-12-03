"""Tests for dcast.datacast."""

from __future__ import annotations

from dataclasses import dataclass, field
from types import MappingProxyType
from typing import Any, Optional, Tuple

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
    assert dcast.datacast(None, None, strict=True) is None
    assert dcast.datacast(True, bool, strict=True) is True
    assert dcast.datacast(42, int, strict=True) == 42
    assert dcast.datacast(3.14, float, strict=True) == 3.14
    assert dcast.datacast("hi", str, strict=True) == "hi"
    sentinel = object()
    assert dcast.datacast(sentinel, Any, strict=True) is sentinel

    assert issubclass(dcast.ValidationError, ValueError)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("123", int, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, int, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(1, float, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(1, bool, strict=True)


def test_primitives_non_strict():
    # strict=False is the default for datacast
    assert dcast.datacast("123", int) == 123
    assert dcast.datacast("123", int, strict=False) == 123
    assert dcast.datacast(True, int, strict=False) == 1
    assert dcast.datacast(4.0, int, strict=False) == 4
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(4.5, int, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("abc", int, strict=False)

    assert dcast.datacast(1, bool, strict=False) is True
    assert dcast.datacast(0, bool, strict=False) is False
    assert dcast.datacast(" True ", bool, strict=False) is True
    assert dcast.datacast("false", bool, strict=False) is False
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(2, bool, strict=False)

    assert dcast.datacast(42, float, strict=False) == 42.0
    assert dcast.datacast("3.5", float, strict=False) == 3.5
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, float, strict=False)

    assert dcast.datacast(123, str, strict=False) == "123"
    assert dcast.datacast(b"hello", str, strict=False) == "hello"
    assert dcast.datacast(bytearray(b"caf\xc3\xa9"), str, strict=False) == "café"
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(b"\xff\xfe", str, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(bytearray(b"\xff"), str, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(b"hello", str, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(None, str, strict=False)


def test_datacast_default():
    assert dcast.datacast("abc", int, default=0) == 0
    assert dcast.datacast("abc", int, strict=False, default=None) is None
    assert dcast.datacast(42, int, default=0) == 42
    assert dcast.datacast("42", int, strict=False, default=0) == 42
    assert dcast.datacast(None, str, strict=False, default="fallback") == "fallback"
    assert dcast.datacast({"y": 2}, Point, default=None) is None

    # default must be keyword-only
    with pytest.raises(TypeError):
        dcast.datacast("abc", int, False, 0)  # type: ignore[misc]

    # Invalid target still raises TypeError even when default is provided
    with pytest.raises(TypeError):
        dcast.datacast(1, range, default=None)


def test_containers_and_unions():
    raw = [1, 2, 3]
    out = dcast.datacast(raw, list[int])
    assert out == [1, 2, 3]
    assert out is not raw

    assert dcast.datacast(("1", "2"), list[int], strict=False) == [1, 2]
    assert dcast.datacast({1: ["10", None]}, dict[str, list[Optional[int]]], strict=False) == {
        "1": [10, None]
    }

    # Strict pass runs first in unions, so int stays int even when str is listed first.
    assert dcast.datacast(42, str | int, strict=False) == 42
    assert type(dcast.datacast(42, str | int, strict=False)) is int
    assert dcast.datacast("42", int | str, strict=False) == "42"
    assert dcast.datacast(3.0, int | None, strict=False) == 3

    with pytest.raises(dcast.ValidationError):
        dcast.datacast({"a": "bad"}, dict[str, int], strict=False)


def test_bytes_bytearray_complex():
    assert dcast.datacast(b"hi", bytes, strict=True) == b"hi"
    assert dcast.datacast(bytearray(b"hi"), bytes, strict=False) == b"hi"
    assert dcast.datacast("café", bytes, strict=False) == "café".encode("utf-8")
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("hi", bytes, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("\ud800", bytes, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(3, bytes, strict=False)

    assert dcast.datacast(bytearray(b"hi"), bytearray, strict=True) == bytearray(b"hi")
    res_ba = dcast.datacast(b"hi", bytearray, strict=False)
    assert res_ba == bytearray(b"hi") and type(res_ba) is bytearray
    assert dcast.datacast("café", bytearray, strict=False) == bytearray("café".encode("utf-8"))
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(b"hi", bytearray, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("\ud800", bytearray, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(3, bytearray, strict=False)

    assert dcast.datacast(1 + 2j, complex, strict=True) == 1 + 2j
    assert dcast.datacast(42, complex, strict=False) == 42 + 0j
    assert dcast.datacast(3.5, complex, strict=False) == 3.5 + 0j
    assert dcast.datacast("1-2j", complex, strict=False) == 1 - 2j
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(42, complex, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, complex, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("bad", complex, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(10**400, complex, strict=False)


def test_tuples_sets_frozensets():
    assert dcast.datacast((1, "a"), tuple, strict=True) == (1, "a")
    assert dcast.datacast([1, "a"], Tuple, strict=False) == (1, "a")
    assert dcast.datacast(["1", "2"], tuple[int, ...], strict=False) == (1, 2)
    assert dcast.datacast(["1", 2], tuple[int, str], strict=False) == (1, "2")
    assert dcast.datacast([], tuple[()], strict=False) == ()
    assert dcast.datacast((), Tuple[()], strict=True) == ()
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2], tuple[int, ...], strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast((1,), tuple[int, str], strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("ab", tuple[str, ...], strict=False)

    s = dcast.datacast(["1", "2", "1"], set[int], strict=False)
    assert s == {1, 2} and type(s) is set
    assert dcast.datacast(frozenset({1, 2}), set[int], strict=False) == {1, 2}
    assert dcast.datacast([[1, 2]], set[tuple[int, ...]], strict=False) == {(1, 2)}
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2], set[int], strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([[1]], set, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([[1]], set[list[int]], strict=False)

    fs = dcast.datacast(["1", "2"], frozenset[int], strict=False)
    assert fs == frozenset({1, 2}) and type(fs) is frozenset
    assert dcast.datacast({1, 2}, frozenset[int], strict=False) == frozenset({1, 2})
    with pytest.raises(dcast.ValidationError):
        dcast.datacast({1, 2}, frozenset[int], strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([[1]], frozenset, strict=False)


def test_unsupported_target():
    with pytest.raises(TypeError):
        dcast.datacast(1, range)


def test_dataclass_mapping_and_instance():
    assert dcast.datacast({"x": 1, "y": 2}, Point, strict=True) == Point(1, 2)
    assert dcast.datacast({"x": 5}, Point, strict=True) == Point(5, 0)
    assert dcast.datacast({"x": "5", "y": "6"}, Point) == Point(5, 6)
    assert dcast.datacast(MappingProxyType({"x": 3, "y": 4}), Point, strict=True) == Point(3, 4)

    with pytest.raises(dcast.ValidationError):
        dcast.datacast({"y": 2}, Point, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast({"x": "1"}, Point, strict=True)

    # Valid instance returned directly; dirty instance coerced in non-strict mode
    p = Point(1, 2)
    assert dcast.datacast(p, Point, strict=True) is p
    dirty = Point("1", "2")  # type: ignore[arg-type]
    assert dcast.datacast(dirty, Point) == Point(1, 2)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(dirty, Point, strict=True)


def test_dataclass_sequence_and_recursive():
    assert dcast.datacast([1, 2], Point) == Point(1, 2)
    assert dcast.datacast(("7",), Point) == Point(7, 0)

    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2], Point, strict=True)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2, 3], Point, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("12", Point, strict=False)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1], KwPoint, strict=False)

    # Recursive dataclass + fresh default_factory per instance
    a = dcast.datacast({"value": 1, "children": [{"value": "2"}]}, Node, strict=False)
    b = dcast.datacast({"value": 10}, Node)
    assert a == Node(1, [Node(2, [])])
    assert b == Node(10, [])
    assert a.children is not b.children


def test_caster():
    lax = dcast.Caster(strict=False)
    assert repr(lax) == "Caster(strict=False)"
    assert lax.validate("42", int) is True
    assert lax.datacast(["1", "2"], Point) == Point(1, 2)

    # Per-call override
    assert lax.validate("42", int, strict=True) is False
    with pytest.raises(dcast.ValidationError):
        lax.datacast("42", int, strict=True)

    strict_caster = dcast.Caster()
    assert strict_caster.strict is True
    assert strict_caster.validate("42", int) is False
    assert strict_caster.datacast("42", int, strict=False) == 42

    # default support on Caster.datacast
    assert lax.datacast("nope", int, default=-1) == -1
    assert lax.datacast("nope", int, default=None) is None
    assert lax.datacast("42", int, strict=True, default=0) == 0
    assert strict_caster.datacast("42", int, default=None) is None
    with pytest.raises(TypeError):
        lax.datacast(1, range, default=None)

    # strict is keyword-only everywhere
    with pytest.raises(TypeError):
        dcast.datacast("42", int, False)  # type: ignore[misc]
    with pytest.raises(TypeError):
        dcast.Caster(False)  # type: ignore[misc]
    with pytest.raises(TypeError):
        lax.validate("42", int, True)  # type: ignore[misc]
    with pytest.raises(TypeError):
        lax.datacast("42", int, True)  # type: ignore[misc]
