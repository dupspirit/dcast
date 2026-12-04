"""Tests for dcast.validate."""

from __future__ import annotations

from dataclasses import dataclass, field
from types import MappingProxyType
from typing import Any, Optional, Tuple, Union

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


def test_primitives_non_strict():
    assert dcast.validate(1, bool, strict=False) is True
    assert dcast.validate(0, bool, strict=False) is True
    assert dcast.validate(2, bool, strict=False) is False
    assert dcast.validate("true", bool, strict=False) is True
    assert dcast.validate("FALSE", bool, strict=False) is True
    assert dcast.validate("yes", bool, strict=False) is False

    assert dcast.validate("123", int, strict=False) is True
    assert dcast.validate("abc", int, strict=False) is False
    assert dcast.validate(True, int, strict=False) is False
    assert dcast.validate(3.0, int, strict=False) is True
    assert dcast.validate(3.5, int, strict=False) is False
    assert dcast.validate(float("inf"), int, strict=False) is False
    assert dcast.validate(float("nan"), int, strict=False) is False

    assert dcast.validate(42, float, strict=False) is True
    assert dcast.validate("3.14", float, strict=False) is True
    assert dcast.validate("nope", float, strict=False) is False
    assert dcast.validate(True, float, strict=False) is False

    assert dcast.validate(123, str, strict=False) is False
    assert dcast.validate(3.5, str, strict=False) is False
    assert dcast.validate(b"hello", str, strict=False) is True
    assert dcast.validate(bytearray(b"caf\xc3\xa9"), str, strict=False) is True
    assert dcast.validate(b"\xff\xfe", str, strict=False) is False
    assert dcast.validate(bytearray(b"\xff"), str, strict=False) is False
    assert dcast.validate(b"hello", str) is False
    assert dcast.validate(bytearray(b"hello"), str) is False
    assert dcast.validate(None, str, strict=False) is False
    assert dcast.validate([1, 2], str, strict=False) is False


def test_containers_and_unions():
    assert dcast.validate([1, 2, 3], list) is True
    assert dcast.validate([1, 2, 3], list[int]) is True
    assert dcast.validate([1, "2"], list[int]) is False
    assert dcast.validate([1, "2"], list[int], strict=False) is True
    assert dcast.validate((1, 2), list[int]) is False
    assert dcast.validate((1, 2), list[int], strict=False) is True

    assert dcast.validate({"a": 1}, dict) is True
    assert dcast.validate({"a": [1, None]}, dict[str, list[Optional[int]]]) is True
    assert dcast.validate({"a": [1, "x"]}, dict[str, list[Optional[int]]]) is False
    assert dcast.validate({"a": [1, "2"]}, dict[str, list[int | None]], strict=False) is True

    assert dcast.validate("hi", Union[int, str]) is True
    assert dcast.validate(3.14, int | str) is False
    assert dcast.validate(3.0, int | str, strict=False) is True


def test_bytes_bytearray_complex():
    # bytes
    assert dcast.validate(b"hi", bytes) is True
    assert dcast.validate(bytearray(b"hi"), bytes) is False
    assert dcast.validate("hi", bytes) is False
    assert dcast.validate(bytearray(b"hi"), bytes, strict=False) is True
    assert dcast.validate("café", bytes, strict=False) is True
    assert dcast.validate("\ud800", bytes, strict=False) is False
    assert dcast.validate(3, bytes, strict=False) is False

    # bytearray
    assert dcast.validate(bytearray(b"hi"), bytearray) is True
    assert dcast.validate(b"hi", bytearray) is False
    assert dcast.validate("hi", bytearray) is False
    assert dcast.validate(b"hi", bytearray, strict=False) is True
    assert dcast.validate("café", bytearray, strict=False) is True
    assert dcast.validate("\ud800", bytearray, strict=False) is False
    assert dcast.validate(3, bytearray, strict=False) is False

    # complex
    assert dcast.validate(1 + 2j, complex) is True
    assert dcast.validate(1.5, complex) is False
    assert dcast.validate(1, complex) is False
    assert dcast.validate("1+2j", complex) is False
    assert dcast.validate(1.5, complex, strict=False) is True
    assert dcast.validate(42, complex, strict=False) is True
    assert dcast.validate(True, complex, strict=False) is False
    assert dcast.validate("1+2j", complex, strict=False) is True
    assert dcast.validate("not-complex", complex, strict=False) is False
    assert dcast.validate(10**400, complex, strict=False) is False


def test_tuples_sets_frozensets():
    # bare & variadic tuple
    assert dcast.validate((1, "a"), tuple) is True
    assert dcast.validate((1, "a"), Tuple) is True
    assert dcast.validate([1, "a"], tuple) is False
    assert dcast.validate([1, "a"], tuple, strict=False) is True
    assert dcast.validate("ab", tuple, strict=False) is False
    assert dcast.validate((1, 2), tuple[int, ...]) is True
    assert dcast.validate((1, "2"), tuple[int, ...]) is False
    assert dcast.validate([1, "2"], tuple[int, ...], strict=False) is True

    # fixed-length & empty tuple
    assert dcast.validate((1, "a"), tuple[int, str]) is True
    assert dcast.validate((1,), tuple[int, str]) is False
    assert dcast.validate((1, "a", 3), tuple[int, str]) is False
    assert dcast.validate(["1", b"2"], tuple[int, str], strict=False) is True
    assert dcast.validate((), tuple[()]) is True
    assert dcast.validate((), Tuple[()]) is True
    assert dcast.validate([], tuple[()], strict=False) is True
    assert dcast.validate((1,), tuple[()]) is False

    # set & frozenset
    assert dcast.validate({1, 2}, set) is True
    assert dcast.validate(frozenset({1, 2}), set) is False
    assert dcast.validate([1, 2], set) is False
    assert dcast.validate(frozenset({1, 2}), set, strict=False) is True
    assert dcast.validate([1, "2"], set[int], strict=False) is True
    assert dcast.validate("abc", set[str], strict=False) is False
    assert dcast.validate([[1]], set, strict=False) is False
    assert dcast.validate([[1]], set[list[int]], strict=False) is False
    assert dcast.validate([], set[list[int]], strict=False) is True
    assert dcast.validate([[1, 2]], set[tuple[int, ...]], strict=False) is True

    assert dcast.validate(frozenset({1, 2}), frozenset) is True
    assert dcast.validate({1, 2}, frozenset) is False
    assert dcast.validate({1, "2"}, frozenset[int], strict=False) is True
    assert dcast.validate(("1", "2"), frozenset[int], strict=False) is True
    assert dcast.validate("abc", frozenset[str], strict=False) is False
    assert dcast.validate([[1]], frozenset, strict=False) is False


def test_unsupported_target():
    with pytest.raises(TypeError):
        dcast.validate(1, range)


def test_strict_is_keyword_only():
    with pytest.raises(TypeError):
        dcast.validate("1", int, False)  # type: ignore[misc]


def test_dataclass_mapping_and_instance():
    # Strict mode requires an actual dataclass instance (dict/Mapping require Rule.DATACLASS_FROM_MAP)
    assert dcast.validate({"x": 1, "y": 2}, Point) is False
    assert dcast.validate({"x": 1, "y": 2}, Point, strict=False) is True
    assert dcast.validate({"x": 1}, Point, strict=False) is True
    assert dcast.validate({"y": 2}, Point, strict=False) is False
    assert dcast.validate({"x": "1"}, Point) is False
    assert dcast.validate({"x": "1"}, Point, strict=False) is True

    # Non-dict Mapping
    assert dcast.validate(MappingProxyType({"x": 1, "y": 2}), Point) is False
    assert dcast.validate(MappingProxyType({"x": 1, "y": 2}), Point, strict=False) is True
    assert dcast.validate(MappingProxyType({"x": "1"}), Point, strict=False) is True

    # Existing instances
    assert dcast.validate(Point(1, 2), Point) is True
    assert dcast.validate(Point("1", 2), Point) is False  # type: ignore[arg-type]
    assert dcast.validate(Point("1", 2), Point, strict=False) is True  # type: ignore[arg-type]


def test_dataclass_sequence_and_recursive():
    # Sequence only allowed in non-strict mode, and never for str/bytes
    assert dcast.validate([1, 2], Point) is False
    assert dcast.validate([1, 2], Point, strict=False) is True
    assert dcast.validate((1,), Point, strict=False) is True
    assert dcast.validate(["1", "2"], Point, strict=False) is True
    assert dcast.validate([1, 2, 3], Point, strict=False) is False
    assert dcast.validate("12", Point, strict=False) is False

    # Required kw_only field cannot be satisfied by a positional sequence
    assert dcast.validate([1], KwPoint, strict=False) is False
    assert dcast.validate({"x": 1, "y": 2}, KwPoint) is False
    assert dcast.validate({"x": 1, "y": 2}, KwPoint, strict=False) is True
    assert dcast.validate(KwPoint(1, y=2), KwPoint) is True

    # Recursive dataclass
    tree = {"value": 1, "children": [{"value": 2}, {"value": "3", "children": []}]}
    assert dcast.validate(tree, Node) is False
    assert dcast.validate(tree, Node, strict=False) is True
    assert dcast.validate(Node(1, [Node(2)]), Node) is True
