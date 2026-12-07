"""Tests for Caster: construction, immutability, repr, alignment, equality, and hashing."""

from __future__ import annotations

from dataclasses import dataclass

import pytest

from dcast import Caster, Rule, ValidationError, validate


@dataclass
class Point:
    x: int
    y: int = 0


@dataclass
class Pair:
    a: int
    b: str = "x"


def test_caster_basics_and_default():
    basic = Caster()
    assert basic.rules == Rule.BASIC
    assert repr(basic) == "Caster(Rule.BASIC)"
    assert basic.validate("42", int) is True
    assert basic.cast(["1", "2"], Point) == Point(1, 2)

    strict_caster = Caster(Rule.NONE)
    assert strict_caster.rules == Rule.NONE
    assert repr(strict_caster) == "Caster(Rule.NONE)"
    assert strict_caster.rule_names == ()
    assert strict_caster.validate("42", int) is False
    with pytest.raises(ValidationError):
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

    # Caster.cast and Caster.validate do not accept a rules override
    with pytest.raises(TypeError):
        basic.cast("42", int, Rule.NONE)  # type: ignore[misc]
    with pytest.raises(TypeError):
        basic.validate("42", int, Rule.NONE)  # type: ignore[misc]


def test_caster_immutability_and_repr():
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


def test_caster_alignment():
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
