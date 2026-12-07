"""Tests for dcast.validate."""

from __future__ import annotations

from dataclasses import dataclass, field
from types import MappingProxyType
from typing import Any, Optional, Tuple, Union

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
    assert dcast.validate(None, None) is True
    assert dcast.validate(None, type(None)) is True
    assert dcast.validate(0, None) is False

    assert dcast.validate(True, bool) is True
    assert dcast.validate(False, bool) is True
    assert dcast.validate(1, bool) is False
    assert dcast.validate("true", bool) is False

    assert dcast.validate(42, int) is True
    assert dcast.validate(True, int) is False
    assert dcast.validate(3.0, int) is False
    assert dcast.validate("42", int) is False

    assert dcast.validate(3.14, float) is True
    assert dcast.validate(3, float) is False
    assert dcast.validate("3.14", float) is False

    assert dcast.validate("hello", str) is True
    assert dcast.validate(123, str) is False
    assert dcast.validate(None, str) is False

    assert dcast.validate(object(), Any) is True
    assert dcast.validate(None, Any) is True


def test_primitives_basic_rules():
    assert dcast.validate(1, bool, Rule.BASIC) is True
    assert dcast.validate(0, bool, Rule.BASIC) is True
    assert dcast.validate(2, bool, Rule.BASIC) is False
    assert dcast.validate("true", bool, Rule.BASIC) is True
    assert dcast.validate("FALSE", bool, Rule.BASIC) is True
    assert dcast.validate("yes", bool, Rule.BASIC) is False

    assert dcast.validate("123", int, Rule.BASIC) is True
    assert dcast.validate("abc", int, Rule.BASIC) is False
    assert dcast.validate(True, int, Rule.BASIC) is False
    assert dcast.validate(3.0, int, Rule.BASIC) is True
    assert dcast.validate(3.5, int, Rule.BASIC) is False
    assert dcast.validate(float("inf"), int, Rule.BASIC) is False
    assert dcast.validate(float("nan"), int, Rule.BASIC) is False

    assert dcast.validate(42, float, Rule.BASIC) is True
    assert dcast.validate("3.14", float, Rule.BASIC) is True
    assert dcast.validate("nope", float, Rule.BASIC) is False
    assert dcast.validate(True, float, Rule.BASIC) is False

    assert dcast.validate(123, str, Rule.BASIC) is False
    assert dcast.validate(3.5, str, Rule.BASIC) is False
    assert dcast.validate(b"hello", str, Rule.BASIC) is True
    assert dcast.validate(bytearray(b"caf\xc3\xa9"), str, Rule.BASIC) is True
    assert dcast.validate(b"\xff\xfe", str, Rule.BASIC) is False
    assert dcast.validate(bytearray(b"\xff"), str, Rule.BASIC) is False
    assert dcast.validate(b"hello", str) is False
    assert dcast.validate(bytearray(b"hello"), str) is False
    assert dcast.validate(None, str, Rule.BASIC) is False
    assert dcast.validate([1, 2], str, Rule.BASIC) is False


def test_containers_and_unions():
    assert dcast.validate([1, 2, 3], list) is True
    assert dcast.validate([1, 2, 3], list[int]) is True
    assert dcast.validate([1, "2"], list[int]) is False
    assert dcast.validate([1, "2"], list[int], Rule.BASIC) is True
    assert dcast.validate((1, 2), list[int]) is False
    assert dcast.validate((1, 2), list[int], Rule.BASIC) is True

    assert dcast.validate({"a": 1}, dict) is True
    assert dcast.validate({"a": [1, None]}, dict[str, list[Optional[int]]]) is True
    assert dcast.validate({"a": [1, "x"]}, dict[str, list[Optional[int]]]) is False
    assert dcast.validate({"a": [1, "2"]}, dict[str, list[int | None]], Rule.BASIC) is True

    assert dcast.validate("hi", Union[int, str]) is True
    assert dcast.validate(3.14, int | str) is False
    assert dcast.validate(3.0, int | str, Rule.BASIC) is True


def test_bytes_bytearray_complex():
    # bytes
    assert dcast.validate(b"hi", bytes) is True
    assert dcast.validate(bytearray(b"hi"), bytes) is False
    assert dcast.validate("hi", bytes) is False
    assert dcast.validate(bytearray(b"hi"), bytes, Rule.BASIC) is True
    assert dcast.validate("café", bytes, Rule.BASIC) is True
    assert dcast.validate("\ud800", bytes, Rule.BASIC) is False
    assert dcast.validate(3, bytes, Rule.BASIC) is False

    # bytearray
    assert dcast.validate(bytearray(b"hi"), bytearray) is True
    assert dcast.validate(b"hi", bytearray) is False
    assert dcast.validate("hi", bytearray) is False
    assert dcast.validate(b"hi", bytearray, Rule.BASIC) is True
    assert dcast.validate("café", bytearray, Rule.BASIC) is True
    assert dcast.validate("\ud800", bytearray, Rule.BASIC) is False
    assert dcast.validate(3, bytearray, Rule.BASIC) is False

    # complex
    assert dcast.validate(1 + 2j, complex) is True
    assert dcast.validate(1.5, complex) is False
    assert dcast.validate(1, complex) is False
    assert dcast.validate("1+2j", complex) is False
    assert dcast.validate(1.5, complex, Rule.BASIC) is True
    assert dcast.validate(42, complex, Rule.BASIC) is True
    assert dcast.validate(True, complex, Rule.BASIC) is False
    assert dcast.validate("1+2j", complex, Rule.BASIC) is True
    assert dcast.validate("not-complex", complex, Rule.BASIC) is False
    assert dcast.validate(10**400, complex, Rule.BASIC) is False


def test_tuples_sets_frozensets():
    # bare & variadic tuple
    assert dcast.validate((1, "a"), tuple) is True
    assert dcast.validate((1, "a"), Tuple) is True
    assert dcast.validate([1, "a"], tuple) is False
    assert dcast.validate([1, "a"], tuple, Rule.BASIC) is True
    assert dcast.validate("ab", tuple, Rule.BASIC) is False
    assert dcast.validate((1, 2), tuple[int, ...]) is True
    assert dcast.validate((1, "2"), tuple[int, ...]) is False
    assert dcast.validate([1, "2"], tuple[int, ...], Rule.BASIC) is True

    # fixed-length & empty tuple
    assert dcast.validate((1, "a"), tuple[int, str]) is True
    assert dcast.validate((1,), tuple[int, str]) is False
    assert dcast.validate((1, "a", 3), tuple[int, str]) is False
    assert dcast.validate(["1", b"2"], tuple[int, str], Rule.BASIC) is True
    assert dcast.validate((), tuple[()]) is True
    assert dcast.validate((), Tuple[()]) is True
    assert dcast.validate([], tuple[()], Rule.BASIC) is True
    assert dcast.validate((1,), tuple[()]) is False

    # set & frozenset
    assert dcast.validate({1, 2}, set) is True
    assert dcast.validate(frozenset({1, 2}), set) is False
    assert dcast.validate([1, 2], set) is False
    assert dcast.validate(frozenset({1, 2}), set, Rule.BASIC) is True
    assert dcast.validate([1, "2"], set[int], Rule.BASIC) is True
    assert dcast.validate("abc", set[str], Rule.BASIC) is False
    assert dcast.validate([[1]], set, Rule.BASIC) is False
    assert dcast.validate([[1]], set[list[int]], Rule.BASIC) is False
    assert dcast.validate([], set[list[int]], Rule.BASIC) is True
    assert dcast.validate([[1, 2]], set[tuple[int, ...]], Rule.BASIC) is True

    assert dcast.validate(frozenset({1, 2}), frozenset) is True
    assert dcast.validate({1, 2}, frozenset) is False
    assert dcast.validate({1, "2"}, frozenset[int], Rule.BASIC) is True
    assert dcast.validate(("1", "2"), frozenset[int], Rule.BASIC) is True
    assert dcast.validate("abc", frozenset[str], Rule.BASIC) is False
    assert dcast.validate([[1]], frozenset, Rule.BASIC) is False


def test_unsupported_target():
    with pytest.raises(TypeError):
        dcast.validate(1, range)


def test_validate_rules_parameter():
    # Defaults to Rule.NONE; accepts positional or keyword rules, iterables, and custom flags
    assert dcast.validate("1", int) is False
    assert dcast.validate("1", int, Rule.NONE) is False
    assert dcast.validate("1", int, rules=Rule.STR_TO_INT) is True
    assert dcast.validate(3.7, int, Rule.BASIC) is False
    assert dcast.validate(3.7, int, [Rule.FLOAT_TO_INT_TRUNC]) is True
    assert dcast.validate("1", int, ()) is False

    # Removed strict parameter and invalid rules values are rejected
    with pytest.raises(TypeError):
        dcast.validate("1", int, strict=False)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        dcast.validate("1", int, True)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        dcast.validate("1", int, "basic")  # type: ignore[arg-type]
    with pytest.raises(ValueError):
        dcast.validate("1", int, -1)
    with pytest.raises(ValueError):
        dcast.validate("1", int, 1 << 127)


def test_dataclass_mapping_and_instance():
    # Strict mode requires an actual dataclass instance (dict/Mapping require Rule.MAP_TO_DATACLASS)
    assert dcast.validate({"x": 1, "y": 2}, Point) is False
    assert dcast.validate({"x": 1, "y": 2}, Point, Rule.BASIC) is True
    assert dcast.validate({"x": 1}, Point, Rule.BASIC) is True
    assert dcast.validate({"y": 2}, Point, Rule.BASIC) is False
    assert dcast.validate({"x": "1"}, Point) is False
    assert dcast.validate({"x": "1"}, Point, Rule.BASIC) is True

    # Non-dict Mapping
    assert dcast.validate(MappingProxyType({"x": 1, "y": 2}), Point) is False
    assert dcast.validate(MappingProxyType({"x": 1, "y": 2}), Point, Rule.BASIC) is True
    assert dcast.validate(MappingProxyType({"x": "1"}), Point, Rule.BASIC) is True

    # Existing instances
    assert dcast.validate(Point(1, 2), Point) is True
    assert dcast.validate(Point("1", 2), Point) is False  # type: ignore[arg-type]
    assert dcast.validate(Point("1", 2), Point, Rule.BASIC) is True  # type: ignore[arg-type]


def test_dataclass_sequence_and_recursive():
    # Sequence only allowed with Rule.SEQ_TO_DATACLASS, and never for str/bytes
    assert dcast.validate([1, 2], Point) is False
    assert dcast.validate([1, 2], Point, Rule.BASIC) is True
    assert dcast.validate((1,), Point, Rule.BASIC) is True
    assert dcast.validate(["1", "2"], Point, Rule.BASIC) is True
    assert dcast.validate([1, 2, 3], Point, Rule.BASIC) is False
    assert dcast.validate("12", Point, Rule.BASIC) is False

    # Required kw_only field cannot be satisfied by a positional sequence
    assert dcast.validate([1], KwPoint, Rule.BASIC) is False
    assert dcast.validate({"x": 1, "y": 2}, KwPoint) is False
    assert dcast.validate({"x": 1, "y": 2}, KwPoint, Rule.BASIC) is True
    assert dcast.validate(KwPoint(1, y=2), KwPoint) is True

    # Recursive dataclass
    tree = {"value": 1, "children": [{"value": 2}, {"value": "3", "children": []}]}
    assert dcast.validate(tree, Node) is False
    assert dcast.validate(tree, Node, Rule.BASIC) is True
    assert dcast.validate(Node(1, [Node(2)]), Node) is True
