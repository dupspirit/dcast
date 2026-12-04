"""Tests for dcast.datacast."""

from __future__ import annotations

from dataclasses import dataclass, field
from types import MappingProxyType
from typing import Any, Optional, Tuple

import pytest

import dcast
from dcast import Rule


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
    assert dcast.datacast(None, None, Rule.NONE) is None
    assert dcast.datacast(True, bool, Rule.NONE) is True
    assert dcast.datacast(42, int, Rule.NONE) == 42
    assert dcast.datacast(3.14, float, Rule.NONE) == 3.14
    assert dcast.datacast("hi", str, Rule.NONE) == "hi"
    sentinel = object()
    assert dcast.datacast(sentinel, Any, Rule.NONE) is sentinel

    assert issubclass(dcast.ValidationError, ValueError)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("123", int, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, int, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(1, float, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(1, bool, Rule.NONE)


def test_primitives_basic():
    # Rule.BASIC is the default for datacast
    assert dcast.datacast("123", int) == 123
    assert dcast.datacast("123", int, Rule.BASIC) == 123
    assert dcast.datacast(4.0, int) == 4
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, int)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(4.5, int)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("abc", int)

    assert dcast.datacast(1, bool) is True
    assert dcast.datacast(0, bool) is False
    assert dcast.datacast(" True ", bool) is True
    assert dcast.datacast("false", bool) is False
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(2, bool)

    assert dcast.datacast(42, float) == 42.0
    assert dcast.datacast("3.5", float) == 3.5
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, float)

    assert dcast.datacast(b"hello", str) == "hello"
    assert dcast.datacast(bytearray(b"caf\xc3\xa9"), str) == "café"
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(123, str)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(b"\xff\xfe", str)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(bytearray(b"\xff"), str)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(b"hello", str, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(None, str)


def test_datacast_default():
    assert dcast.datacast("abc", int, default=0) == 0
    assert dcast.datacast("abc", int, Rule.BASIC, default=None) is None
    assert dcast.datacast(42, int, default=0) == 42
    assert dcast.datacast("42", int, Rule.BASIC, default=0) == 42
    assert dcast.datacast(None, str, default="fallback") == "fallback"
    assert dcast.datacast({"y": 2}, Point, default=None) is None
    assert dcast.datacast({"y": 2}, Point, default=Point(0, 0)) == Point(0, 0)
    assert dcast.datacast("bad", list[int], default=[1, 2]) == [1, 2]
    assert dcast.datacast(object(), int | str, default="ok") == "ok"

    # default must be keyword-only
    with pytest.raises(TypeError):
        dcast.datacast("abc", int, Rule.BASIC, 0)  # type: ignore[misc]

    # Invalid target still raises TypeError even when default is provided
    with pytest.raises(TypeError):
        dcast.datacast(1, range, default=None)

    # default is eagerly and strictly validated (must be None or exact target type)
    with pytest.raises(TypeError):
        dcast.datacast(42, int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        dcast.datacast("abc", int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        dcast.datacast(42, int, default=True)
    with pytest.raises(TypeError):
        dcast.datacast([1], list[int], default=(1,))
    with pytest.raises(TypeError):
        dcast.datacast([1], list[int], default=["1"])
    with pytest.raises(TypeError):
        dcast.datacast(Point(1, 2), Point, default={"x": 0, "y": 0})  # type: ignore[call-overload]


def test_containers_and_unions():
    raw = [1, 2, 3]
    out = dcast.datacast(raw, list[int])
    assert out == [1, 2, 3]
    assert out is not raw

    assert dcast.datacast(("1", "2"), list[int]) == [1, 2]
    assert dcast.datacast({b"1": ["10", None]}, dict[str, list[Optional[int]]]) == {
        "1": [10, None]
    }

    # Exact pass runs first in unions, so int stays int even when str is listed first.
    assert dcast.datacast(42, str | int) == 42
    assert type(dcast.datacast(42, str | int)) is int
    assert dcast.datacast("42", int | str) == "42"
    assert dcast.datacast(3.0, int | None) == 3

    with pytest.raises(dcast.ValidationError):
        dcast.datacast({"a": "bad"}, dict[str, int])


def test_bytes_bytearray_complex():
    assert dcast.datacast(b"hi", bytes, Rule.NONE) == b"hi"
    assert dcast.datacast(bytearray(b"hi"), bytes) == b"hi"
    assert dcast.datacast("café", bytes) == "café".encode("utf-8")
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("hi", bytes, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("\ud800", bytes)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(3, bytes)

    assert dcast.datacast(bytearray(b"hi"), bytearray, Rule.NONE) == bytearray(b"hi")
    res_ba = dcast.datacast(b"hi", bytearray)
    assert res_ba == bytearray(b"hi") and type(res_ba) is bytearray
    assert dcast.datacast("café", bytearray) == bytearray("café".encode("utf-8"))
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(b"hi", bytearray, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("\ud800", bytearray)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(3, bytearray)

    assert dcast.datacast(1 + 2j, complex, Rule.NONE) == 1 + 2j
    assert dcast.datacast(42, complex) == 42 + 0j
    assert dcast.datacast(3.5, complex) == 3.5 + 0j
    assert dcast.datacast("1-2j", complex) == 1 - 2j
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(42, complex, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(True, complex)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("bad", complex)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(10**400, complex)


def test_tuples_sets_frozensets():
    assert dcast.datacast((1, "a"), tuple, Rule.NONE) == (1, "a")
    assert dcast.datacast([1, "a"], Tuple) == (1, "a")
    assert dcast.datacast(["1", "2"], tuple[int, ...]) == (1, 2)
    assert dcast.datacast(["1", b"2"], tuple[int, str]) == (1, "2")
    assert dcast.datacast([], tuple[()]) == ()
    assert dcast.datacast((), Tuple[()], Rule.NONE) == ()
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2], tuple[int, ...], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast((1,), tuple[int, str], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("ab", tuple[str, ...])

    s = dcast.datacast(["1", "2", "1"], set[int])
    assert s == {1, 2} and type(s) is set
    assert dcast.datacast(frozenset({1, 2}), set[int]) == {1, 2}
    assert dcast.datacast([[1, 2]], set[tuple[int, ...]]) == {(1, 2)}
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2], set[int], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([[1]], set)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([[1]], set[list[int]])

    fs = dcast.datacast(["1", "2"], frozenset[int])
    assert fs == frozenset({1, 2}) and type(fs) is frozenset
    assert dcast.datacast({1, 2}, frozenset[int]) == frozenset({1, 2})
    with pytest.raises(dcast.ValidationError):
        dcast.datacast({1, 2}, frozenset[int], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([[1]], frozenset)


def test_unsupported_target():
    with pytest.raises(TypeError):
        dcast.datacast(1, range)


def test_dataclass_mapping_and_instance():
    assert dcast.datacast({"x": 1, "y": 2}, Point) == Point(1, 2)
    assert dcast.datacast({"x": 5}, Point) == Point(5, 0)
    assert dcast.datacast({"x": "5", "y": "6"}, Point) == Point(5, 6)
    assert dcast.datacast(MappingProxyType({"x": 3, "y": 4}), Point) == Point(3, 4)

    with pytest.raises(dcast.ValidationError):
        dcast.datacast({"x": 1, "y": 2}, Point, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(MappingProxyType({"x": 3, "y": 4}), Point, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast({"y": 2}, Point)

    # Valid instance returned directly; dirty instance coerced when rules allow
    p = Point(1, 2)
    assert dcast.datacast(p, Point, Rule.NONE) is p
    dirty = Point("1", "2")  # type: ignore[arg-type]
    assert dcast.datacast(dirty, Point) == Point(1, 2)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast(dirty, Point, Rule.NONE)


def test_dataclass_sequence_and_recursive():
    assert dcast.datacast([1, 2], Point) == Point(1, 2)
    assert dcast.datacast(("7",), Point) == Point(7, 0)

    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2], Point, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1, 2, 3], Point)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast("12", Point)
    with pytest.raises(dcast.ValidationError):
        dcast.datacast([1], KwPoint)

    # Recursive dataclass + fresh default_factory per instance
    a = dcast.datacast({"value": 1, "children": [{"value": "2"}]}, Node)
    b = dcast.datacast({"value": 10}, Node)
    assert a == Node(1, [Node(2, [])])
    assert b == Node(10, [])
    assert a.children is not b.children


def test_caster():
    basic = dcast.Caster()
    assert basic.rules == Rule.BASIC
    assert repr(basic) == "Caster(Rule.BASIC)"
    assert basic.validate("42", int) is True
    assert basic.cast(["1", "2"], Point) == Point(1, 2)

    strict_caster = dcast.Caster(Rule.NONE)
    assert strict_caster.rules == Rule.NONE
    assert repr(strict_caster) == "Caster(Rule.NONE)"
    assert strict_caster.rule_names == ()
    assert strict_caster.validate("42", int) is False
    with pytest.raises(dcast.ValidationError):
        strict_caster.cast("42", int)

    # default support on Caster.cast
    assert basic.cast("nope", int, default=-1) == -1
    assert basic.cast("nope", int, default=None) is None
    assert strict_caster.cast("42", int, default=None) is None
    with pytest.raises(TypeError):
        basic.cast(1, range, default=None)
    with pytest.raises(TypeError):
        basic.cast(42, int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        basic.cast("nope", int, default=True)

    # Caster.cast does not accept a rules override
    with pytest.raises(TypeError):
        basic.cast("42", int, Rule.NONE)  # type: ignore[misc]
    with pytest.raises(TypeError):
        basic.validate("42", int, strict=True)  # type: ignore[call-arg]


def test_error_messages_and_paths():
    # Root mismatch includes value repr
    with pytest.raises(dcast.ValidationError, match=r"^Expected int, got str \('abc'\)$"):
        dcast.datacast("abc", int)

    # Sequence index tracking (list, variadic tuple, fixed tuple, iterable)
    with pytest.raises(
        dcast.ValidationError, match=r"^At \[2\]: Expected int, got str \('bad'\)$"
    ):
        dcast.datacast([1, "2", "bad"], list[int])

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Expected int, got str \('x'\)$"
    ):
        dcast.datacast((1, "x"), tuple[int, ...])

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Expected str, got list \(\[\]\)$"
    ):
        dcast.datacast((1, []), tuple[int, str])

    with pytest.raises(
        dcast.ValidationError,
        match=r"^At \[0\]: Expected tuple of length 2, got length 3$",
    ):
        dcast.datacast([(1, 2, 3)], list[tuple[int, int]])

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Expected int, got str \('bad'\)$"
    ):
        dcast.datacast((x for x in [1, "bad"]), list[int], Rule.EXTENDED)

    # Mapping value vs key failure
    with pytest.raises(
        dcast.ValidationError, match=r"^At \['b'\]: Expected int, got str \('bad'\)$"
    ):
        dcast.datacast({"a": 1, "b": "bad"}, dict[str, int])

    with pytest.raises(
        dcast.ValidationError,
        match=r"^At \[key 'bad'\]: Expected int, got str \('bad'\)$",
    ):
        dcast.datacast({"bad": "v"}, dict[int, str])

    # Set item failure
    with pytest.raises(
        dcast.ValidationError, match=r"^At <item>: Expected int, got str \('x'\)$"
    ):
        dcast.datacast({"x"}, set[int])

    # Dataclass field, nested path, positional sequence, missing field, wrong root type
    with pytest.raises(
        dcast.ValidationError,
        match=r"^At children\[0\]\.children\[1\]\.value: Expected int, got str \('bad'\)$",
    ):
        dcast.datacast(
            {"value": 1, "children": [{"value": 2, "children": [{"value": 3}, {"value": "bad"}]}]},
            Node,
        )

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Missing required field 'x'$"
    ):
        dcast.datacast([{"x": 1}, {"y": 2}], list[Point])

    with pytest.raises(
        dcast.ValidationError, match=r"^At y: Expected int, got str \('bad'\)$"
    ):
        dcast.datacast([1, "bad"], Point)

    with pytest.raises(
        dcast.ValidationError, match=r"^Expected Point, got int \(123\)$"
    ):
        dcast.datacast(123, Point)

    # Union formats member types
    with pytest.raises(
        dcast.ValidationError,
        match=r"^At \[0\]: Expected int \| None, got str \('abc'\)$",
    ):
        dcast.datacast(["abc"], list[int | None])

    # Long value repr is truncated
    long_str = "a" * 200
    with pytest.raises(dcast.ValidationError) as exc_info:
        dcast.datacast(long_str, int)
    msg = str(exc_info.value)
    assert msg.startswith("Expected int, got str ('aaaa")
    assert msg.endswith("...)")
    assert len(msg) < 120

    # Broken __repr__ falls back safely
    class BrokenRepr:
        def __repr__(self) -> str:
            raise RuntimeError("boom")

    with pytest.raises(
        dcast.ValidationError,
        match=r"^Expected int, got BrokenRepr \(<unprintable BrokenRepr>\)$",
    ):
        dcast.datacast(BrokenRepr(), int)

    # Deep nesting (> inline capacity of 16) expands path buffer cleanly
    nested: dict = {"value": "bad"}
    for _ in range(20):
        nested = {"value": 1, "children": [nested]}
    with pytest.raises(dcast.ValidationError) as exc_info:
        dcast.datacast(nested, Node)
    expected_path = ".".join(["children[0]"] * 20) + ".value"
    assert str(exc_info.value) == f"At {expected_path}: Expected int, got str ('bad')"
