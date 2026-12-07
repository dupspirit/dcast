"""Tests for typing constructs and Enum: Union, Optional, Annotated, NewType, Literal, Enum."""

from __future__ import annotations

from enum import Enum, Flag, IntEnum
from typing import Annotated, Literal, NewType, Union

import pytest

from dcast import Rule, ValidationError, cast, validate

UserId = NewType("UserId", int)
AdminId = NewType("AdminId", UserId)


class Color(Enum):
    RED = "red"
    GREEN = "green"
    BLUE = "blue"


class Status(IntEnum):
    OK = 200
    NOT_FOUND = 404


class Overlap(Enum):
    A = "B"
    B = "A"


class Perm(Flag):
    READ = 1
    WRITE = 2


def test_unions():
    assert validate("hi", Union[int, str]) is True
    assert validate(3.14, int | str) is False
    assert validate(3.0, int | str, Rule.BASIC) is True

    # Exact pass runs first in unions, so int stays int even when str is listed first.
    assert cast(42, str | int) == 42
    assert type(cast(42, str | int)) is int
    assert cast("42", int | str) == "42"
    assert cast(3.0, int | None) == 3


def test_annotated_and_newtype():
    # Annotated unwraps metadata, including unhashable metadata like dicts
    assert validate(42, Annotated[int, "meta"]) is True
    assert validate("42", Annotated[int, "meta"]) is False
    assert cast("42", Annotated[int, {"min": 0}]) == 42
    assert cast(["1", "2"], list[Annotated[int, "id"]]) == [1, 2]

    # NewType unwraps transitively
    assert validate(7, UserId) is True
    assert validate("7", UserId) is False
    assert cast("7", UserId) == 7
    assert cast("9", AdminId) == 9
    assert cast(("1", "2"), list[Annotated[AdminId, "nested"]]) == [1, 2]


def test_literal(assert_aligned):
    T = Literal[1, "a", True, None, Color.RED]

    for ok in (1, "a", True, None, Color.RED):
        assert_aligned(ok, T, Rule.NONE, True)
        assert_aligned(ok, T, Rule.BASIC, True)
        assert cast(ok, T) == ok

    # Strict type identity: bool vs int, int vs float, Enum vs raw value
    assert validate(True, Literal[1]) is False
    assert validate(1, Literal[True]) is False
    assert validate(0, Literal[False]) is False
    assert validate(False, Literal[0]) is False
    assert validate(1.0, Literal[1]) is False
    assert validate(200, Literal[Status.OK]) is False
    assert validate(Status.OK, Literal[200]) is False
    assert validate("red", Literal[Color.RED]) is False

    # Literal does not coerce even under Rule.BASIC
    assert_aligned("1", Literal[1], Rule.BASIC, False)
    assert_aligned(True, Literal[1], Rule.BASIC, False)

    # Error message mentions Literal[...]
    with pytest.raises(ValidationError, match=r"Literal\[1, 'a'\]"):
        cast(2, Literal[1, "a"])

    # Inside Union
    assert cast("x", Literal["x"] | int) == "x"
    assert cast("42", Literal["x"] | int) == 42


def test_enum(assert_aligned):
    # Strict mode: exact enum member only
    assert_aligned(Color.RED, Color, Rule.NONE, True)
    assert_aligned("red", Color, Rule.NONE, False)
    assert_aligned("RED", Color, Rule.NONE, False)
    assert_aligned(Status.OK, Status, Rule.NONE, True)
    assert_aligned(200, Status, Rule.NONE, False)

    # VALUE_TO_ENUM (in BASIC)
    assert cast("red", Color) is Color.RED
    assert cast(200, Status) is Status.OK
    assert cast(1, Perm) is Perm.READ
    assert_aligned("RED", Color, Rule.BASIC, False)
    assert_aligned("unknown", Color, Rule.BASIC, False)

    # Typed Enum value coercion via mixin spec under VALUE_TO_ENUM
    assert cast("200", Status, Rule.VALUE_TO_ENUM | Rule.STR_TO_INT) is Status.OK
    assert cast(200.0, Status, Rule.VALUE_TO_ENUM | Rule.FLOAT_TO_INT_EXACT) is Status.OK
    assert_aligned("200", Status, Rule.VALUE_TO_ENUM, False)

    # bool vs int invariant preserved on IntEnum
    class Bit(IntEnum):
        OFF = 0
        ON = 1

    assert_aligned(True, Bit, Rule.VALUE_TO_ENUM, False)
    assert cast(True, Bit, Rule.VALUE_TO_ENUM | Rule.BOOL_TO_INT) is Bit.ON
    # String non-int still falls through to NAME_TO_ENUM
    assert cast("OK", Status, Rule.VALUE_TO_ENUM | Rule.NAME_TO_ENUM | Rule.STR_TO_INT) is Status.OK

    # NAME_TO_ENUM (in EXTENDED)
    assert cast("RED", Color, Rule.NAME_TO_ENUM) is Color.RED
    assert cast("OK", Status, Rule.EXTENDED) is Status.OK
    assert_aligned("red", Color, Rule.NAME_TO_ENUM, False)
    assert_aligned(123, Color, Rule.NAME_TO_ENUM, False)

    # Precedence: VALUE_TO_ENUM runs before NAME_TO_ENUM
    assert cast("A", Overlap, Rule.VALUE_TO_ENUM | Rule.NAME_TO_ENUM) is Overlap.B
    assert cast("RED", Color, Rule.EXTENDED) is Color.RED

    # Non-compilable mixin before value base should still detect int mixin
    class TagMixin:
        pass

    class TaggedIntEnum(TagMixin, int, Enum):
        ONE = 1
        TWO = 2

    assert cast("1", TaggedIntEnum, Rule.VALUE_TO_ENUM | Rule.STR_TO_INT) is TaggedIntEnum.ONE
    assert_aligned("1", TaggedIntEnum, Rule.VALUE_TO_ENUM | Rule.STR_TO_INT, True)

    # default= validation
    assert cast("nope", Color, default=Color.BLUE) is Color.BLUE
    with pytest.raises(TypeError):
        cast("nope", Color, default="blue")
