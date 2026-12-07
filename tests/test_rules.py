"""Tests for Rule bitflags, presets, composition, and rules parameter validation."""

from __future__ import annotations

import pytest

from dcast import Rule, ValidationError, cast, validate


def test_rule_composition_and_presets():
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


def test_rules_parameter_validation():
    # validate defaults to Rule.NONE; accepts positional or keyword rules, iterables, and custom flags
    assert validate("1", int) is False
    assert validate("1", int, Rule.NONE) is False
    assert validate("1", int, rules=Rule.STR_TO_INT) is True
    assert validate(3.7, int, Rule.BASIC) is False
    assert validate(3.7, int, [Rule.FLOAT_TO_INT_TRUNC]) is True
    assert validate("1", int, ()) is False

    # Removed strict parameter and invalid rules values are rejected
    with pytest.raises(TypeError):
        validate("1", int, strict=False)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        validate("1", int, True)  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        validate("1", int, "basic")  # type: ignore[arg-type]
    with pytest.raises(ValueError):
        validate("1", int, -1)
    with pytest.raises(ValueError):
        validate("1", int, 1 << 127)

    # Invalid rules inputs on cast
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
