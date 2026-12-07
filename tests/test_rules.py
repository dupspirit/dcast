"""Focused tests for Rule bitflags, presets, invariants, and C Caster."""

from __future__ import annotations

from collections import OrderedDict
from dataclasses import dataclass
from types import MappingProxyType

import pytest

import dcast
from dcast import Caster, Rule, ValidationError, cast, validate


@dataclass
class Pair:
    a: int
    b: str = "x"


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


def test_collection_and_iter_exclusions():
    # list
    assert cast((1, 2), list[int], Rule.TUPLE_TO_LIST) == [1, 2]
    assert sorted(cast({1, 2}, list[int], Rule.SET_TO_LIST)) == [1, 2]
    assert cast((x for x in range(3)), list[int], Rule.ITER_TO_LIST) == [0, 1, 2]
    assert cast("abc", list[str], Rule.STR_TO_LIST) == ["a", "b", "c"]
    # ITER_TO_* must exclude str, bytes, bytearray, Mapping
    for bad in ("abc", b"abc", bytearray(b"abc"), {"a": 1}, MappingProxyType({"a": 1})):
        with pytest.raises(ValidationError):
            cast(bad, list, Rule.ITER_TO_LIST)

    # tuple (var & fixed)
    assert cast([1, 2], tuple[int, ...], Rule.LIST_TO_TUPLE) == (1, 2)
    assert sorted(cast({1, 2}, tuple[int, ...], Rule.SET_TO_TUPLE)) == [1, 2]
    assert cast((x for x in range(2)), tuple[int, int], Rule.ITER_TO_TUPLE) == (0, 1)
    with pytest.raises(ValidationError):
        cast((x for x in range(3)), tuple[int, int], Rule.ITER_TO_TUPLE)
    with pytest.raises(ValidationError):
        cast((x for x in range(1)), tuple[int, int], Rule.ITER_TO_TUPLE)
    assert cast("ab", tuple[str, str], Rule.STR_TO_TUPLE) == ("a", "b")
    for bad in ("ab", b"ab", {"a": 1}):
        with pytest.raises(ValidationError):
            cast(bad, tuple, Rule.ITER_TO_TUPLE)

    # set / frozenset
    assert cast(frozenset({1, 2}), set[int], Rule.FROZENSET_TO_SET) == {1, 2}
    assert cast({1, 2}, frozenset[int], Rule.SET_TO_FROZENSET) == frozenset({1, 2})
    with pytest.raises(ValidationError):
        cast({1, 2}, frozenset[int], Rule.FROZENSET_TO_SET)
    with pytest.raises(ValidationError):
        cast(frozenset({1, 2}), set[int], Rule.SET_TO_FROZENSET)
    assert cast([1, 2], set[int], Rule.SEQ_TO_SET) == {1, 2}
    assert cast((1, 2), frozenset[int], Rule.SEQ_TO_SET) == frozenset({1, 2})
    assert cast(range(3), set[int], Rule.ITER_TO_SET) == {0, 1, 2}
    assert cast("aba", set[str], Rule.STR_TO_SET) == {"a", "b"}
    for bad in ("ab", b"ab", {"a": 1}):
        with pytest.raises(ValidationError):
            cast(bad, set, Rule.ITER_TO_SET)

    # dict
    od = OrderedDict([("a", 1), ("b", 2)])
    assert cast(od, dict[str, int], Rule.MAP_TO_DICT) == {"a": 1, "b": 2}
    assert cast(MappingProxyType({"a": 1}), dict[str, int], Rule.MAP_TO_DICT) == {"a": 1}
    assert cast([("a", 1), ["b", 2]], dict[str, int], Rule.ITER_TO_DICT) == {"a": 1, "b": 2}
    # Rejects 2-char strings inside iterable (no dict(["ab"]) footgun)
    with pytest.raises(ValidationError):
        cast(["ab"], dict[str, str], Rule.ITER_TO_DICT)
    for bad in ("ab", b"ab", MappingProxyType({"a": 1})):
        with pytest.raises(ValidationError):
            cast(bad, dict, Rule.ITER_TO_DICT)

    # dataclass
    assert cast({"a": 1}, Pair, Rule.MAP_TO_DATACLASS) == Pair(1, "x")
    assert cast([1, "y"], Pair, Rule.SEQ_TO_DATACLASS) == Pair(1, "y")
    assert cast((x for x in (1, "y")), Pair, Rule.ITER_TO_DATACLASS) == Pair(1, "y")
    with pytest.raises(ValidationError):
        cast((x for x in (1, "y", "extra")), Pair, Rule.ITER_TO_DATACLASS)
    for bad in ("ab", b"ab", {"a": 1}):
        with pytest.raises(ValidationError):
            cast(bad, Pair, Rule.ITER_TO_DATACLASS)


def test_rule_composition_and_validation():
    # Iterable of flags and bitwise operations
    assert cast("42", int, (Rule.STR_TO_INT,)) == 42
    assert cast("42", int, [Rule.STR_TO_INT, Rule.STR_TO_FLOAT]) == 42
    assert cast(42, int, ()) == 42
    with pytest.raises(ValidationError):
        cast("42", int, ())

    # Removing a flag from BASIC
    no_str_int = Rule.BASIC & ~Rule.STR_TO_INT
    assert cast(3.0, int, no_str_int) == 3
    with pytest.raises(ValidationError):
        cast("42", int, no_str_int)

    # Preset boundaries
    assert not (Rule.BOOL_TO_INT & Rule.BASIC)
    assert (Rule.BOOL_TO_INT & Rule.EXTENDED) == Rule.BOOL_TO_INT
    assert not (Rule.NUMERIC_TO_STR & Rule.BASIC)
    assert (Rule.NUMERIC_TO_STR & Rule.EXTENDED) == Rule.NUMERIC_TO_STR
    assert not (Rule.IGNORE_EXTRA_KEYS & Rule.EXTENDED)
    assert not (Rule.IGNORE_EXTRA_KEYS & Rule.UNSAFE)
    assert (Rule.IGNORE_EXTRA_KEYS & Rule.ALL) == Rule.IGNORE_EXTRA_KEYS
    assert not (Rule.DATETIME_TO_DATE & Rule.EXTENDED)
    assert (Rule.DATETIME_TO_DATE & Rule.UNSAFE) == Rule.DATETIME_TO_DATE
    assert not (Rule.DATETIME_TO_TIME & Rule.EXTENDED)
    assert (Rule.DATETIME_TO_TIME & Rule.UNSAFE) == Rule.DATETIME_TO_TIME
    assert Rule.ALL == (Rule.EXTENDED | Rule.UNSAFE | Rule.IGNORE_EXTRA_KEYS)

    # Invalid rules inputs
    with pytest.raises(TypeError):
        cast(1, int, True)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        cast(1, int, "STR_TO_INT")  # type: ignore[arg-type]
    with pytest.raises(ValueError):
        cast(1, int, -1)
    with pytest.raises(ValueError, match="Unknown rule bit"):
        cast(1, int, 1 << Rule.ALL.bit_length())
    with pytest.raises(ValueError, match="Unknown rule bit"):
        cast(1, int, 1 << 127)
    with pytest.raises(ValueError, match="out of range"):
        cast(1, int, 1 << 128)


def test_caster_immutability_and_alignment():
    c = Caster((Rule.STR_TO_INT, Rule.STR_TO_FLOAT))
    assert c.rules == (Rule.STR_TO_INT | Rule.STR_TO_FLOAT)
    assert isinstance(c.rules, Rule)
    assert c.rule_names == ("STR_TO_INT", "STR_TO_FLOAT")
    assert repr(c) == "Caster(Rule.STR_TO_INT | Rule.STR_TO_FLOAT)"

    # Compact preset decomposition in Caster.__repr__
    assert repr(Caster(Rule.NONE)) == "Caster(Rule.NONE)"
    assert repr(Caster(Rule.ALL)) == "Caster(Rule.ALL)"
    assert (
        repr(Caster(Rule.BASIC | Rule.FLOAT_TO_INT_TRUNC))
        == "Caster(Rule.BASIC | Rule.FLOAT_TO_INT_TRUNC)"
    )
    assert (
        repr(Caster(Rule.EXTENDED | Rule.FLOAT_TO_INT_TRUNC))
        == "Caster(Rule.EXTENDED | Rule.FLOAT_TO_INT_TRUNC)"
    )
    assert repr(Caster(Rule.BASIC | Rule.UNSAFE)) == "Caster(Rule.BASIC | Rule.UNSAFE)"
    assert (
        repr(Caster(Rule.UNSAFE | Rule.STR_TO_INT))
        == "Caster(Rule.UNSAFE | Rule.STR_TO_INT)"
    )

    # Truly immutable at C level
    with pytest.raises(AttributeError):
        c.rules = Rule.ALL  # type: ignore[misc]
    with pytest.raises(AttributeError):
        c.rule_names = ()  # type: ignore[misc]
    with pytest.raises(AttributeError):
        c.extra = 123  # type: ignore[attr-defined]

    # Alignment invariant: validate(obj, typ) == (cast(obj, typ) succeeds)
    samples = [
        ("42", int),
        (3.5, int),
        (True, int),
        (True, str),
        (b"hi", str),
        ((1, 2), list[int]),
        ("abc", list[str]),
        ({"a": 1}, Pair),
        ([1, "y"], Pair),
        (Pair(1, "y"), Pair),
    ]
    for preset in (Rule.NONE, Rule.BASIC, Rule.EXTENDED, Rule.UNSAFE, Rule.ALL):
        caster = Caster(preset)
        for obj, typ in samples:
            ok = caster.validate(obj, typ)
            assert validate(obj, typ, preset) is ok
            try:
                caster.cast(obj, typ)
                succeeded = True
            except ValidationError:
                succeeded = False
            assert ok is succeeded, f"Mismatch for {preset!r}, {obj!r} -> {typ!r}"

    # Default validate(obj, typ) aligns with Rule.NONE
    for obj, typ in samples:
        assert validate(obj, typ) is Caster(Rule.NONE).validate(obj, typ)


def test_caster_equality_and_hashing():
    a = Caster(Rule.BASIC)
    b = Caster(Rule.BASIC)
    c = Caster(Rule.EXTENDED)
    d = Caster((Rule.STR_TO_INT, Rule.STR_TO_FLOAT))
    e = Caster(Rule.STR_TO_INT | Rule.STR_TO_FLOAT)

    assert a == b
    assert not (a != b)
    assert a != c
    assert not (a == c)
    assert d == e
    assert hash(a) == hash(b)
    assert hash(d) == hash(e)
    assert len({a, b, c, d, e}) == 3
    assert {a: "basic"}[b] == "basic"

    # Non-Caster comparison and ordering
    assert (a == Rule.BASIC) is False
    assert (a != Rule.BASIC) is True
    with pytest.raises(TypeError):
        _ = a < c  # type: ignore[operator]
