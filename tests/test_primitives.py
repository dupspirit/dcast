"""Tests for built-in primitive types: None, Any, bool, int, float, complex, str, bytes, bytearray."""

from __future__ import annotations

from typing import Any

import pytest

from dcast import Caster, Rule, ValidationError, cast, validate


def test_primitives_strict():
    assert validate(None, None) is True
    assert validate(None, type(None)) is True
    assert validate(0, None) is False
    assert cast(None, None, Rule.NONE) is None

    assert validate(True, bool) is True
    assert validate(False, bool) is True
    assert validate(1, bool) is False
    assert validate("true", bool) is False
    assert cast(True, bool, Rule.NONE) is True

    assert validate(42, int) is True
    assert validate(True, int) is False
    assert validate(3.0, int) is False
    assert validate("42", int) is False
    assert cast(42, int, Rule.NONE) == 42

    assert validate(3.14, float) is True
    assert validate(3, float) is False
    assert validate("3.14", float) is False
    assert cast(3.14, float, Rule.NONE) == 3.14

    assert validate("hello", str) is True
    assert validate(123, str) is False
    assert validate(None, str) is False
    assert cast("hi", str, Rule.NONE) == "hi"

    sentinel = object()
    assert validate(sentinel, Any) is True
    assert validate(None, Any) is True
    assert cast(sentinel, Any, Rule.NONE) is sentinel

    assert issubclass(ValidationError, ValueError)
    with pytest.raises(ValidationError):
        cast("123", int, Rule.NONE)
    with pytest.raises(ValidationError):
        cast(True, int, Rule.NONE)
    with pytest.raises(ValidationError):
        cast(1, float, Rule.NONE)
    with pytest.raises(ValidationError):
        cast(1, bool, Rule.NONE)


def test_primitives_basic():
    # Rule.BASIC is the default for cast
    assert validate("123", int, Rule.BASIC) is True
    assert validate("abc", int, Rule.BASIC) is False
    assert validate(True, int, Rule.BASIC) is False
    assert validate(3.0, int, Rule.BASIC) is True
    assert validate(3.5, int, Rule.BASIC) is False
    assert validate(float("inf"), int, Rule.BASIC) is False
    assert validate(float("nan"), int, Rule.BASIC) is False
    assert cast("123", int) == 123
    assert cast("123", int, Rule.BASIC) == 123
    assert cast(4.0, int) == 4
    with pytest.raises(ValidationError):
        cast(True, int)
    with pytest.raises(ValidationError):
        cast(4.5, int)
    with pytest.raises(ValidationError):
        cast("abc", int)

    assert validate(1, bool, Rule.BASIC) is True
    assert validate(0, bool, Rule.BASIC) is True
    assert validate(2, bool, Rule.BASIC) is False
    assert validate("true", bool, Rule.BASIC) is True
    assert validate("FALSE", bool, Rule.BASIC) is True
    assert validate("yes", bool, Rule.BASIC) is False
    assert cast(1, bool) is True
    assert cast(0, bool) is False
    assert cast(" True ", bool) is True
    assert cast("false", bool) is False
    assert cast("\u00a0true\u3000", bool) is True
    assert cast("\vfalse\f", bool) is False
    assert validate("\u20031\u00a0", bool, Rule.STR_TO_BOOL) is True
    with pytest.raises(ValidationError):
        cast(2, bool)

    assert validate(42, float, Rule.BASIC) is True
    assert validate("3.14", float, Rule.BASIC) is True
    assert validate("nope", float, Rule.BASIC) is False
    assert validate(True, float, Rule.BASIC) is False
    assert cast(42, float) == 42.0
    assert cast("3.5", float) == 3.5
    with pytest.raises(ValidationError):
        cast(True, float)

    assert validate(123, str, Rule.BASIC) is False
    assert validate(3.5, str, Rule.BASIC) is False
    assert validate(b"hello", str, Rule.BASIC) is True
    assert validate(bytearray(b"caf\xc3\xa9"), str, Rule.BASIC) is True
    assert validate(b"\xff\xfe", str, Rule.BASIC) is False
    assert validate(bytearray(b"\xff"), str, Rule.BASIC) is False
    assert validate(b"hello", str) is False
    assert validate(bytearray(b"hello"), str) is False
    assert validate(None, str, Rule.BASIC) is False
    assert validate([1, 2], str, Rule.BASIC) is False
    assert cast(b"hello", str) == "hello"
    assert cast(bytearray(b"caf\xc3\xa9"), str) == "café"
    with pytest.raises(ValidationError):
        cast(123, str)
    with pytest.raises(ValidationError):
        cast(b"\xff\xfe", str)
    with pytest.raises(ValidationError):
        cast(bytearray(b"\xff"), str)
    with pytest.raises(ValidationError):
        cast(b"hello", str, Rule.NONE)
    with pytest.raises(ValidationError):
        cast(None, str)


def test_bytes_bytearray_and_memoryview():
    # bytes
    assert validate(b"hi", bytes) is True
    assert validate(bytearray(b"hi"), bytes) is False
    assert validate("hi", bytes) is False
    assert validate(bytearray(b"hi"), bytes, Rule.BASIC) is True
    assert validate("café", bytes, Rule.BASIC) is True
    assert validate("\ud800", bytes, Rule.BASIC) is False
    assert validate(3, bytes, Rule.BASIC) is False
    assert cast(b"hi", bytes, Rule.NONE) == b"hi"
    assert cast(bytearray(b"hi"), bytes) == b"hi"
    assert cast("café", bytes) == "café".encode("utf-8")
    with pytest.raises(ValidationError):
        cast("hi", bytes, Rule.NONE)
    with pytest.raises(ValidationError):
        cast("\ud800", bytes)
    with pytest.raises(ValidationError):
        cast(3, bytes)

    # bytearray
    assert validate(bytearray(b"hi"), bytearray) is True
    assert validate(b"hi", bytearray) is False
    assert validate("hi", bytearray) is False
    assert validate(b"hi", bytearray, Rule.BASIC) is True
    assert validate("café", bytearray, Rule.BASIC) is True
    assert validate("\ud800", bytearray, Rule.BASIC) is False
    assert validate(3, bytearray, Rule.BASIC) is False
    assert cast(bytearray(b"hi"), bytearray, Rule.NONE) == bytearray(b"hi")
    res_ba = cast(b"hi", bytearray)
    assert res_ba == bytearray(b"hi") and type(res_ba) is bytearray
    assert cast("café", bytearray) == bytearray("café".encode("utf-8"))
    with pytest.raises(ValidationError):
        cast(b"hi", bytearray, Rule.NONE)
    with pytest.raises(ValidationError):
        cast("\ud800", bytearray)
    with pytest.raises(ValidationError):
        cast(3, bytearray)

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


def test_complex():
    assert validate(1 + 2j, complex) is True
    assert validate(1.5, complex) is False
    assert validate(1, complex) is False
    assert validate("1+2j", complex) is False
    assert validate(1.5, complex, Rule.BASIC) is True
    assert validate(42, complex, Rule.BASIC) is True
    assert validate(True, complex, Rule.BASIC) is False
    assert validate("1+2j", complex, Rule.BASIC) is True
    assert validate("not-complex", complex, Rule.BASIC) is False
    assert validate(10**400, complex, Rule.BASIC) is False

    assert cast(1 + 2j, complex, Rule.NONE) == 1 + 2j
    assert cast(42, complex) == 42 + 0j
    assert cast(3.5, complex) == 3.5 + 0j
    assert cast("1-2j", complex) == 1 - 2j
    with pytest.raises(ValidationError):
        cast(42, complex, Rule.NONE)
    with pytest.raises(ValidationError):
        cast(True, complex)
    with pytest.raises(ValidationError):
        cast("bad", complex)
    with pytest.raises(ValidationError):
        cast(10**400, complex)


def test_individual_primitive_rules():
    # bool rules
    assert cast(1, bool, Rule.INT_TO_BOOL) is True
    assert cast("true", bool, Rule.STR_TO_BOOL) is True
    assert cast("nonempty", bool, Rule.ANY_TO_BOOL) is True
    assert cast([], bool, Rule.ANY_TO_BOOL) is False
    # Specific beats fallback: "false" stays False when both STR_TO_BOOL and ANY_TO_BOOL are set
    assert cast("false", bool, Rule.STR_TO_BOOL | Rule.ANY_TO_BOOL) is False
    with pytest.raises(ValidationError):
        cast("true", bool, Rule.INT_TO_BOOL)

    # int rules
    assert cast(True, int, Rule.BOOL_TO_INT) == 1
    assert cast(3.0, int, Rule.FLOAT_TO_INT_EXACT) == 3
    with pytest.raises(ValidationError):
        cast(3.7, int, Rule.FLOAT_TO_INT_EXACT)
    assert cast(3.7, int, Rule.FLOAT_TO_INT_TRUNC) == 3
    assert cast(-3.7, int, Rule.FLOAT_TO_INT_TRUNC) == -3
    with pytest.raises(ValidationError):
        cast(float("inf"), int, Rule.FLOAT_TO_INT_TRUNC)
    with pytest.raises(ValidationError):
        cast(float("nan"), int, Rule.FLOAT_TO_INT_TRUNC)
    assert cast(" 42 ", int, Rule.STR_TO_INT) == 42

    # float & complex bool separation
    assert cast(3, float, Rule.INT_TO_FLOAT) == 3.0
    with pytest.raises(ValidationError):
        cast(True, float, Rule.INT_TO_FLOAT)
    assert cast(True, float, Rule.BOOL_TO_FLOAT) == 1.0
    assert cast("2.5", float, Rule.STR_TO_FLOAT) == 2.5

    assert cast(3, complex, Rule.NUMERIC_TO_COMPLEX) == 3 + 0j
    with pytest.raises(ValidationError):
        cast(True, complex, Rule.NUMERIC_TO_COMPLEX)
    assert cast(True, complex, Rule.BOOL_TO_COMPLEX) == 1 + 0j
    assert cast("1+2j", complex, Rule.STR_TO_COMPLEX) == 1 + 2j

    # str rules + bool separation + specific-beats-fallback
    assert cast(1 + 2j, str, Rule.NUMERIC_TO_STR) == "(1+2j)"
    with pytest.raises(ValidationError):
        cast(True, str, Rule.NUMERIC_TO_STR)
    assert cast(True, str, Rule.BOOL_TO_STR) == "True"
    assert cast(b"ok", str, Rule.BYTES_TO_STR) == "ok"
    assert cast([1, 2], str, Rule.ANY_TO_STR) == "[1, 2]"
    # BYTES_TO_STR beats ANY_TO_STR
    assert cast(b"ok", str, Rule.BYTES_TO_STR | Rule.ANY_TO_STR) == "ok"
    with pytest.raises(ValidationError):
        cast(b"\xff", str, Rule.BYTES_TO_STR | Rule.ANY_TO_STR)

    # bytes / bytearray rules
    assert cast(bytearray(b"a"), bytes, Rule.BYTEARRAY_TO_BYTES) == b"a"
    assert cast("a", bytes, Rule.STR_TO_BYTES) == b"a"
    assert cast(b"a", bytearray, Rule.BYTES_TO_BYTEARRAY) == bytearray(b"a")
    assert cast("a", bytearray, Rule.STR_TO_BYTEARRAY) == bytearray(b"a")
