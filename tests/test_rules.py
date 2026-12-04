"""Focused tests for Rule bitflags, presets, invariants, and C Caster."""

from __future__ import annotations

from collections import OrderedDict
from dataclasses import dataclass
from types import MappingProxyType

import pytest

import dcast
from dcast import Caster, Rule, ValidationError, datacast, validate


@dataclass
class Pair:
    a: int
    b: str = "x"


def test_individual_primitive_rules():
    # bool rules
    assert datacast(1, bool, Rule.BOOL_FROM_INT) is True
    assert datacast("true", bool, Rule.BOOL_FROM_STR) is True
    assert datacast("nonempty", bool, Rule.BOOL_FROM_ANY) is True
    assert datacast([], bool, Rule.BOOL_FROM_ANY) is False
    # Specific beats fallback: "false" stays False when both BOOL_FROM_STR and BOOL_FROM_ANY are set
    assert datacast("false", bool, Rule.BOOL_FROM_STR | Rule.BOOL_FROM_ANY) is False
    with pytest.raises(ValidationError):
        datacast("true", bool, Rule.BOOL_FROM_INT)

    # int rules
    assert datacast(True, int, Rule.INT_FROM_BOOL) == 1
    assert datacast(3.0, int, Rule.INT_FROM_FLOAT_EXACT) == 3
    with pytest.raises(ValidationError):
        datacast(3.7, int, Rule.INT_FROM_FLOAT_EXACT)
    assert datacast(3.7, int, Rule.INT_FROM_FLOAT_TRUNC) == 3
    assert datacast(-3.7, int, Rule.INT_FROM_FLOAT_TRUNC) == -3
    with pytest.raises(ValidationError):
        datacast(float("inf"), int, Rule.INT_FROM_FLOAT_TRUNC)
    with pytest.raises(ValidationError):
        datacast(float("nan"), int, Rule.INT_FROM_FLOAT_TRUNC)
    assert datacast(" 42 ", int, Rule.INT_FROM_STR) == 42

    # float & complex bool separation
    assert datacast(3, float, Rule.FLOAT_FROM_INT) == 3.0
    with pytest.raises(ValidationError):
        datacast(True, float, Rule.FLOAT_FROM_INT)
    assert datacast(True, float, Rule.FLOAT_FROM_BOOL) == 1.0
    assert datacast("2.5", float, Rule.FLOAT_FROM_STR) == 2.5

    assert datacast(3, complex, Rule.COMPLEX_FROM_NUMERIC) == 3 + 0j
    with pytest.raises(ValidationError):
        datacast(True, complex, Rule.COMPLEX_FROM_NUMERIC)
    assert datacast(True, complex, Rule.COMPLEX_FROM_BOOL) == 1 + 0j
    assert datacast("1+2j", complex, Rule.COMPLEX_FROM_STR) == 1 + 2j

    # str rules + bool separation + specific-beats-fallback
    assert datacast(1 + 2j, str, Rule.STR_FROM_NUMERIC) == "(1+2j)"
    with pytest.raises(ValidationError):
        datacast(True, str, Rule.STR_FROM_NUMERIC)
    assert datacast(True, str, Rule.STR_FROM_BOOL) == "True"
    assert datacast(b"ok", str, Rule.STR_FROM_BYTES) == "ok"
    assert datacast([1, 2], str, Rule.STR_FROM_ANY) == "[1, 2]"
    # STR_FROM_BYTES beats STR_FROM_ANY
    assert datacast(b"ok", str, Rule.STR_FROM_BYTES | Rule.STR_FROM_ANY) == "ok"
    with pytest.raises(ValidationError):
        datacast(b"\xff", str, Rule.STR_FROM_BYTES | Rule.STR_FROM_ANY)

    # bytes / bytearray rules
    assert datacast(bytearray(b"a"), bytes, Rule.BYTES_FROM_BYTEARRAY) == b"a"
    assert datacast("a", bytes, Rule.BYTES_FROM_STR) == b"a"
    assert datacast(b"a", bytearray, Rule.BYTEARRAY_FROM_BYTES) == bytearray(b"a")
    assert datacast("a", bytearray, Rule.BYTEARRAY_FROM_STR) == bytearray(b"a")


def test_collection_and_iter_exclusions():
    # list
    assert datacast((1, 2), list[int], Rule.LIST_FROM_TUPLE) == [1, 2]
    assert sorted(datacast({1, 2}, list[int], Rule.LIST_FROM_SET)) == [1, 2]
    assert datacast((x for x in range(3)), list[int], Rule.LIST_FROM_ITER) == [0, 1, 2]
    assert datacast("abc", list[str], Rule.LIST_FROM_STR) == ["a", "b", "c"]
    # *_FROM_ITER must exclude str, bytes, bytearray, Mapping
    for bad in ("abc", b"abc", bytearray(b"abc"), {"a": 1}, MappingProxyType({"a": 1})):
        with pytest.raises(ValidationError):
            datacast(bad, list, Rule.LIST_FROM_ITER)

    # tuple (var & fixed)
    assert datacast([1, 2], tuple[int, ...], Rule.TUPLE_FROM_LIST) == (1, 2)
    assert sorted(datacast({1, 2}, tuple[int, ...], Rule.TUPLE_FROM_SET)) == [1, 2]
    assert datacast((x for x in range(2)), tuple[int, int], Rule.TUPLE_FROM_ITER) == (0, 1)
    with pytest.raises(ValidationError):
        datacast((x for x in range(3)), tuple[int, int], Rule.TUPLE_FROM_ITER)
    with pytest.raises(ValidationError):
        datacast((x for x in range(1)), tuple[int, int], Rule.TUPLE_FROM_ITER)
    assert datacast("ab", tuple[str, str], Rule.TUPLE_FROM_STR) == ("a", "b")
    for bad in ("ab", b"ab", {"a": 1}):
        with pytest.raises(ValidationError):
            datacast(bad, tuple, Rule.TUPLE_FROM_ITER)

    # set / frozenset
    assert datacast(frozenset({1, 2}), set[int], Rule.SET_FROM_ANYSET) == {1, 2}
    assert datacast([1, 2], set[int], Rule.SET_FROM_SEQ) == {1, 2}
    assert datacast((1, 2), frozenset[int], Rule.SET_FROM_SEQ) == frozenset({1, 2})
    assert datacast(range(3), set[int], Rule.SET_FROM_ITER) == {0, 1, 2}
    assert datacast("aba", set[str], Rule.SET_FROM_STR) == {"a", "b"}
    for bad in ("ab", b"ab", {"a": 1}):
        with pytest.raises(ValidationError):
            datacast(bad, set, Rule.SET_FROM_ITER)

    # dict
    od = OrderedDict([("a", 1), ("b", 2)])
    assert datacast(od, dict[str, int], Rule.DICT_FROM_MAP) == {"a": 1, "b": 2}
    assert datacast(MappingProxyType({"a": 1}), dict[str, int], Rule.DICT_FROM_MAP) == {"a": 1}
    assert datacast([("a", 1), ["b", 2]], dict[str, int], Rule.DICT_FROM_ITER) == {"a": 1, "b": 2}
    # Rejects 2-char strings inside iterable (no dict(["ab"]) footgun)
    with pytest.raises(ValidationError):
        datacast(["ab"], dict[str, str], Rule.DICT_FROM_ITER)
    for bad in ("ab", b"ab", MappingProxyType({"a": 1})):
        with pytest.raises(ValidationError):
            datacast(bad, dict, Rule.DICT_FROM_ITER)

    # dataclass
    assert datacast({"a": 1}, Pair, Rule.DATACLASS_FROM_MAP) == Pair(1, "x")
    assert datacast([1, "y"], Pair, Rule.DATACLASS_FROM_SEQ) == Pair(1, "y")
    assert datacast((x for x in (1, "y")), Pair, Rule.DATACLASS_FROM_ITER) == Pair(1, "y")
    with pytest.raises(ValidationError):
        datacast((x for x in (1, "y", "extra")), Pair, Rule.DATACLASS_FROM_ITER)
    for bad in ("ab", b"ab", {"a": 1}):
        with pytest.raises(ValidationError):
            datacast(bad, Pair, Rule.DATACLASS_FROM_ITER)


def test_rule_composition_and_validation():
    # Iterable of flags and bitwise operations
    assert datacast("42", int, (Rule.INT_FROM_STR,)) == 42
    assert datacast("42", int, [Rule.INT_FROM_STR, Rule.FLOAT_FROM_STR]) == 42
    assert datacast(42, int, ()) == 42
    with pytest.raises(ValidationError):
        datacast("42", int, ())

    # Removing a flag from BASIC
    no_str_int = Rule.BASIC & ~Rule.INT_FROM_STR
    assert datacast(3.0, int, no_str_int) == 3
    with pytest.raises(ValidationError):
        datacast("42", int, no_str_int)

    # Preset boundaries
    assert not (Rule.INT_FROM_BOOL & Rule.BASIC)
    assert (Rule.INT_FROM_BOOL & Rule.EXTENDED) == Rule.INT_FROM_BOOL
    assert not (Rule.STR_FROM_NUMERIC & Rule.BASIC)
    assert (Rule.STR_FROM_NUMERIC & Rule.EXTENDED) == Rule.STR_FROM_NUMERIC
    assert not (Rule.IGNORE_EXTRA_KEYS & Rule.EXTENDED)
    assert not (Rule.IGNORE_EXTRA_KEYS & Rule.UNSAFE)
    assert (Rule.IGNORE_EXTRA_KEYS & Rule.ALL) == Rule.IGNORE_EXTRA_KEYS
    assert not (Rule.DATE_FROM_DATETIME & Rule.EXTENDED)
    assert (Rule.DATE_FROM_DATETIME & Rule.UNSAFE) == Rule.DATE_FROM_DATETIME
    assert not (Rule.TIME_FROM_DATETIME & Rule.EXTENDED)
    assert (Rule.TIME_FROM_DATETIME & Rule.UNSAFE) == Rule.TIME_FROM_DATETIME
    assert Rule.ALL == (Rule.EXTENDED | Rule.UNSAFE | Rule.IGNORE_EXTRA_KEYS)

    # Invalid rules inputs
    with pytest.raises(TypeError):
        datacast(1, int, True)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        datacast(1, int, "INT_FROM_STR")  # type: ignore[arg-type]
    with pytest.raises(ValueError):
        datacast(1, int, -1)
    with pytest.raises(ValueError, match="Unknown rule bit"):
        datacast(1, int, 1 << 67)
    with pytest.raises(ValueError, match="Unknown rule bit"):
        datacast(1, int, 1 << 127)
    with pytest.raises(ValueError, match="out of range"):
        datacast(1, int, 1 << 128)


def test_caster_immutability_and_alignment():
    c = Caster((Rule.INT_FROM_STR, Rule.FLOAT_FROM_STR))
    assert c.rules == (Rule.INT_FROM_STR | Rule.FLOAT_FROM_STR)
    assert isinstance(c.rules, Rule)
    assert c.rule_names == ("INT_FROM_STR", "FLOAT_FROM_STR")
    assert repr(c) == "Caster(Rule.INT_FROM_STR | Rule.FLOAT_FROM_STR)"

    # Compact preset decomposition in Caster.__repr__
    assert repr(Caster(Rule.NONE)) == "Caster(Rule.NONE)"
    assert repr(Caster(Rule.ALL)) == "Caster(Rule.ALL)"
    assert (
        repr(Caster(Rule.BASIC | Rule.INT_FROM_FLOAT_TRUNC))
        == "Caster(Rule.BASIC | Rule.INT_FROM_FLOAT_TRUNC)"
    )
    assert (
        repr(Caster(Rule.EXTENDED | Rule.INT_FROM_FLOAT_TRUNC))
        == "Caster(Rule.EXTENDED | Rule.INT_FROM_FLOAT_TRUNC)"
    )
    assert repr(Caster(Rule.BASIC | Rule.UNSAFE)) == "Caster(Rule.BASIC | Rule.UNSAFE)"
    assert (
        repr(Caster(Rule.UNSAFE | Rule.INT_FROM_STR))
        == "Caster(Rule.UNSAFE | Rule.INT_FROM_STR)"
    )

    # Truly immutable at C level
    with pytest.raises(AttributeError):
        c.rules = Rule.ALL  # type: ignore[misc]
    with pytest.raises(AttributeError):
        c.rule_names = ()  # type: ignore[misc]
    with pytest.raises(AttributeError):
        c.extra = 123  # type: ignore[attr-defined]

    # Alignment invariant: validate(v, T) == (datacast(v, T) succeeds)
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
        for val, target in samples:
            ok = caster.validate(val, target)
            try:
                caster.cast(val, target)
                succeeded = True
            except ValidationError:
                succeeded = False
            assert ok is succeeded, f"Mismatch for {preset!r}, {val!r} -> {target!r}"

    # Top-level validate(strict=True/False) aligns with Rule.NONE / Rule.BASIC
    for val, target in samples:
        assert validate(val, target, strict=True) is Caster(Rule.NONE).validate(val, target)
        assert validate(val, target, strict=False) is Caster(Rule.BASIC).validate(val, target)
