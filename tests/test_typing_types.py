"""Tests for Phase 1 typing & structural types: Annotated, NewType, Literal, Enum, TypedDict, NamedTuple."""

from __future__ import annotations

from collections import namedtuple
from dataclasses import dataclass
from enum import Enum, Flag, IntEnum
import sys
from types import MappingProxyType
from typing import Annotated, Literal, NamedTuple, NewType, TypedDict

import pytest

from dcast import Caster, Rule, ValidationError, cast, validate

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


class UserTD(TypedDict):
    name: str
    age: int


class _TreeBase(TypedDict):
    value: int


class TreeTD(_TreeBase, total=False):
    child: TreeTD


if sys.version_info >= (3, 11):
    from typing import NotRequired, Required

    class PartialTD(TypedDict, total=False):
        name: Required[str]
        age: int
        nick: NotRequired[str]


class Coord(NamedTuple):
    x: int
    y: int = 0


class NTNode(NamedTuple):
    value: int
    next: NTNode | None = None


@dataclass
class UserDC:
    name: str
    age: int


LegacyPair = namedtuple("LegacyPair", ["a", "b"], defaults=[10])


def _assert_aligned(value, target, rules, expected_ok):
    caster = Caster(rules)
    assert caster.validate(value, target) is expected_ok
    if rules == Rule.NONE:
        assert validate(value, target, strict=True) is expected_ok
    if rules == Rule.BASIC:
        assert validate(value, target, strict=False) is expected_ok
    if expected_ok:
        cast(value, target, rules)
        caster.cast(value, target)
    else:
        with pytest.raises(ValidationError):
            cast(value, target, rules)
        with pytest.raises(ValidationError):
            caster.cast(value, target)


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


def test_literal():
    T = Literal[1, "a", True, None, Color.RED]

    for ok in (1, "a", True, None, Color.RED):
        _assert_aligned(ok, T, Rule.NONE, True)
        _assert_aligned(ok, T, Rule.BASIC, True)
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
    _assert_aligned("1", Literal[1], Rule.BASIC, False)
    _assert_aligned(True, Literal[1], Rule.BASIC, False)

    # Error message mentions Literal[...]
    with pytest.raises(ValidationError, match=r"Literal\[1, 'a'\]"):
        cast(2, Literal[1, "a"])

    # Inside Union
    assert cast("x", Literal["x"] | int) == "x"
    assert cast("42", Literal["x"] | int) == 42


def test_enum():
    # Strict mode: exact enum member only
    _assert_aligned(Color.RED, Color, Rule.NONE, True)
    _assert_aligned("red", Color, Rule.NONE, False)
    _assert_aligned("RED", Color, Rule.NONE, False)
    _assert_aligned(Status.OK, Status, Rule.NONE, True)
    _assert_aligned(200, Status, Rule.NONE, False)

    # ENUM_FROM_VALUE (in BASIC)
    assert cast("red", Color) is Color.RED
    assert cast(200, Status) is Status.OK
    assert cast(1, Perm) is Perm.READ
    _assert_aligned("RED", Color, Rule.BASIC, False)
    _assert_aligned("unknown", Color, Rule.BASIC, False)

    # Typed Enum value coercion via mixin spec under ENUM_FROM_VALUE
    assert cast("200", Status, Rule.ENUM_FROM_VALUE | Rule.INT_FROM_STR) is Status.OK
    assert cast(200.0, Status, Rule.ENUM_FROM_VALUE | Rule.INT_FROM_FLOAT_EXACT) is Status.OK
    _assert_aligned("200", Status, Rule.ENUM_FROM_VALUE, False)
    # bool vs int invariant preserved on IntEnum
    class Bit(IntEnum):
        OFF = 0
        ON = 1

    _assert_aligned(True, Bit, Rule.ENUM_FROM_VALUE, False)
    assert cast(True, Bit, Rule.ENUM_FROM_VALUE | Rule.INT_FROM_BOOL) is Bit.ON
    # String non-int still falls through to ENUM_FROM_NAME
    assert cast("OK", Status, Rule.ENUM_FROM_VALUE | Rule.ENUM_FROM_NAME | Rule.INT_FROM_STR) is Status.OK

    # ENUM_FROM_NAME (in EXTENDED)
    assert cast("RED", Color, Rule.ENUM_FROM_NAME) is Color.RED
    assert cast("OK", Status, Rule.EXTENDED) is Status.OK
    _assert_aligned("red", Color, Rule.ENUM_FROM_NAME, False)
    _assert_aligned(123, Color, Rule.ENUM_FROM_NAME, False)

    # Precedence: ENUM_FROM_VALUE runs before ENUM_FROM_NAME
    assert cast("A", Overlap, Rule.ENUM_FROM_VALUE | Rule.ENUM_FROM_NAME) is Overlap.B
    assert cast("RED", Color, Rule.EXTENDED) is Color.RED

    # default= validation
    assert cast("nope", Color, default=Color.BLUE) is Color.BLUE
    with pytest.raises(TypeError):
        cast("nope", Color, default="blue")


def test_typeddict():
    # Strict mode
    _assert_aligned({"name": "Alice", "age": 30}, UserTD, Rule.NONE, True)
    _assert_aligned({"name": "Alice", "age": "30"}, UserTD, Rule.NONE, False)
    _assert_aligned({"name": "Alice"}, UserTD, Rule.NONE, False)
    _assert_aligned({"name": "Alice", "age": 30, "extra": 99}, UserTD, Rule.NONE, False)
    _assert_aligned(MappingProxyType({"name": "Alice", "age": 30}), UserTD, Rule.NONE, False)

    # Basic mode: coerces field values, accepts Mapping, rejects extra keys by default
    assert cast({"name": "Alice", "age": "30"}, UserTD) == {
        "name": "Alice",
        "age": 30,
    }
    _assert_aligned({"name": "Alice", "age": "30", "extra": 99}, UserTD, Rule.BASIC, False)
    assert cast(
        {"name": "Alice", "age": "30", "extra": 99},
        UserTD,
        Rule.BASIC | Rule.IGNORE_EXTRA_KEYS,
    ) == {"name": "Alice", "age": 30}
    assert cast(MappingProxyType({"name": "Bob", "age": "25"}), UserTD) == {
        "name": "Bob",
        "age": 25,
    }

    # DICT_FROM_ITER (in EXTENDED)
    assert cast([("name", "Eve"), ("age", "20")], UserTD, Rule.EXTENDED) == {
        "name": "Eve",
        "age": 20,
    }
    _assert_aligned([("name", "Eve"), ("age", "20")], UserTD, Rule.BASIC, False)

    # Recursive TypedDict (with total=False subclass for optional child)
    tree = {"value": "1", "child": {"value": "2"}}
    assert cast(tree, TreeTD) == {"value": 1, "child": {"value": 2}}
    assert validate({"value": 1, "child": {"value": 2}}, TreeTD) is True
    assert validate({"value": 1}, TreeTD) is True
    _assert_aligned({}, TreeTD, Rule.NONE, False)

    # Error path reporting
    with pytest.raises(ValidationError, match=r"At \['age'\]:"):
        cast({"name": "Alice", "age": "bad"}, UserTD)
    with pytest.raises(ValidationError, match=r"Missing required key 'name'"):
        cast({"age": 30}, UserTD)


@pytest.mark.skipif(
    sys.version_info < (3, 11),
    reason="typing.Required and typing.NotRequired require Python 3.11+",
)
def test_typeddict_required_not_required():
    # total=False + Required / NotRequired
    _assert_aligned({"name": "Alice"}, PartialTD, Rule.NONE, True)
    _assert_aligned({}, PartialTD, Rule.NONE, False)
    assert cast({"name": "Alice", "age": "40"}, PartialTD) == {
        "name": "Alice",
        "age": 40,
    }
    _assert_aligned({"name": "Alice", "nick": 123}, PartialTD, Rule.NONE, False)


def test_namedtuple():
    c = Coord(1, 2)
    # Strict mode: exact instance with valid fields
    _assert_aligned(c, Coord, Rule.NONE, True)
    assert cast(c, Coord, Rule.NONE) is c
    _assert_aligned(Coord("1", 2), Coord, Rule.NONE, False)
    _assert_aligned((1, 2), Coord, Rule.NONE, False)
    _assert_aligned({"x": 1, "y": 2}, Coord, Rule.NONE, False)

    # Existing instance with coercible field rebuilds instance
    assert cast(Coord("1", "2"), Coord) == Coord(1, 2)

    # NAMEDTUPLE_FROM_SEQ (in BASIC)
    assert cast([1, "2"], Coord) == Coord(1, 2)
    assert cast(("3",), Coord) == Coord(3, 0)
    _assert_aligned((1, 2, 3), Coord, Rule.BASIC, False)
    _assert_aligned((), Coord, Rule.BASIC, False)

    # NAMEDTUPLE_FROM_MAP (in BASIC)
    assert cast({"x": "5"}, Coord) == Coord(5, 0)
    assert cast(MappingProxyType({"x": "5", "y": "6"}), Coord) == Coord(5, 6)
    _assert_aligned({"y": 6}, Coord, Rule.BASIC, False)

    # NAMEDTUPLE_FROM_ITER (in EXTENDED) + exclusions
    assert cast((str(i) for i in (7, 8)), Coord, Rule.EXTENDED) == Coord(7, 8)
    _assert_aligned((i for i in (7, 8)), Coord, Rule.BASIC, False)
    for bad in ("12", b"12", bytearray(b"12"), {"x": 1}):
        with pytest.raises(ValidationError):
            cast(bad, Coord, Rule.NAMEDTUPLE_FROM_ITER)

    # collections.namedtuple (untyped fields default to Any)
    assert cast([1], LegacyPair) == LegacyPair(1, 10)
    assert validate(LegacyPair("a", "b"), LegacyPair) is True

    # Recursive NamedTuple
    node = cast({"value": "1", "next": ["2"]}, NTNode)
    assert node == NTNode(1, NTNode(2, None))
    assert validate(node, NTNode) is True

    # Error path reporting
    with pytest.raises(ValidationError, match=r"At y:"):
        cast({"x": 1, "y": "bad"}, Coord)


def test_ignore_extra_keys_rule_and_precedence():
    # Extra keys rejected in NONE, BASIC, and EXTENDED for TypedDict, dataclass, and NamedTuple
    for target, payload in (
        (UserTD, {"name": "Alice", "age": 30, "extra": 1}),
        (UserDC, {"name": "Alice", "age": 30, "extra": 1}),
        (Coord, {"x": 1, "y": 2, "extra": 3}),
    ):
        _assert_aligned(payload, target, Rule.BASIC, False)
        _assert_aligned(MappingProxyType(payload), target, Rule.BASIC, False)
        _assert_aligned(payload, target, Rule.EXTENDED, False)
        _assert_aligned(MappingProxyType(payload), target, Rule.EXTENDED, False)
        _assert_aligned(payload, target, Rule.BASIC | Rule.IGNORE_EXTRA_KEYS, True)
        _assert_aligned(payload, target, Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS, True)
        _assert_aligned(MappingProxyType(payload), target, Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS, True)
        _assert_aligned(payload, target, Rule.ALL, True)

    assert cast(
        {"name": "Alice", "age": "30", "extra": 1}, UserDC, Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS
    ) == UserDC("Alice", 30)
    assert cast({"x": "1", "extra": 9}, Coord, Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS) == Coord(
        1, 0
    )
    assert cast(
        [("name", "Eve"), ("age", "20"), ("extra", 1)],
        UserTD,
        Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS,
    ) == {
        "name": "Eve",
        "age": 20,
    }
    _assert_aligned(
        [("name", "Eve"), ("age", "20"), ("extra", 1)],
        UserTD,
        Rule.BASIC | Rule.DICT_FROM_ITER,
        False,
    )

    # First precedence: extra key error fires before field value errors or missing required keys
    for target, bad_payload in (
        (UserTD, {"age": "not-an-int", "extra": 1}),
        (UserDC, {"age": "not-an-int", "extra": 1}),
        (Coord, {"y": "not-an-int", "extra": 1}),
    ):
        with pytest.raises(ValidationError, match=r"Unexpected key 'extra'"):
            cast(bad_payload, target, Rule.BASIC)
        with pytest.raises(ValidationError, match=r"Unexpected key 'extra'"):
            cast(MappingProxyType(bad_payload), target, Rule.BASIC)
