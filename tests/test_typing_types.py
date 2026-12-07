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


def _assert_aligned(obj, typ, rules, expected_ok):
    caster = Caster(rules)
    assert caster.validate(obj, typ) is expected_ok
    assert validate(obj, typ, rules) is expected_ok
    if rules == Rule.NONE:
        assert validate(obj, typ) is expected_ok
    if expected_ok:
        cast(obj, typ, rules)
        caster.cast(obj, typ)
    else:
        with pytest.raises(ValidationError):
            cast(obj, typ, rules)
        with pytest.raises(ValidationError):
            caster.cast(obj, typ)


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

    # VALUE_TO_ENUM (in BASIC)
    assert cast("red", Color) is Color.RED
    assert cast(200, Status) is Status.OK
    assert cast(1, Perm) is Perm.READ
    _assert_aligned("RED", Color, Rule.BASIC, False)
    _assert_aligned("unknown", Color, Rule.BASIC, False)

    # Typed Enum value coercion via mixin spec under VALUE_TO_ENUM
    assert cast("200", Status, Rule.VALUE_TO_ENUM | Rule.STR_TO_INT) is Status.OK
    assert cast(200.0, Status, Rule.VALUE_TO_ENUM | Rule.FLOAT_TO_INT_EXACT) is Status.OK
    _assert_aligned("200", Status, Rule.VALUE_TO_ENUM, False)
    # bool vs int invariant preserved on IntEnum
    class Bit(IntEnum):
        OFF = 0
        ON = 1

    _assert_aligned(True, Bit, Rule.VALUE_TO_ENUM, False)
    assert cast(True, Bit, Rule.VALUE_TO_ENUM | Rule.BOOL_TO_INT) is Bit.ON
    # String non-int still falls through to NAME_TO_ENUM
    assert cast("OK", Status, Rule.VALUE_TO_ENUM | Rule.NAME_TO_ENUM | Rule.STR_TO_INT) is Status.OK

    # NAME_TO_ENUM (in EXTENDED)
    assert cast("RED", Color, Rule.NAME_TO_ENUM) is Color.RED
    assert cast("OK", Status, Rule.EXTENDED) is Status.OK
    _assert_aligned("red", Color, Rule.NAME_TO_ENUM, False)
    _assert_aligned(123, Color, Rule.NAME_TO_ENUM, False)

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
    _assert_aligned("1", TaggedIntEnum, Rule.VALUE_TO_ENUM | Rule.STR_TO_INT, True)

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

    # ITER_TO_DICT (in EXTENDED)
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


def test_typeddict_typing_extensions_fallback(monkeypatch):
    import types as _types
    from typing import Generic, TypeVar

    T = TypeVar("T")

    class FakeRequired(Generic[T]):
        pass

    class FakeNotRequired(Generic[T]):
        pass

    class FakeTD(dict):
        __annotations__ = {
            "req": FakeRequired[int],
            "opt": FakeNotRequired[str],
        }
        __required_keys__ = frozenset({"req"})
        __optional_keys__ = frozenset({"opt"})

    fake_te = _types.ModuleType("typing_extensions")
    fake_te.Required = FakeRequired  # type: ignore[attr-defined]
    fake_te.NotRequired = FakeNotRequired  # type: ignore[attr-defined]
    fake_te.is_typeddict = lambda tp: tp is FakeTD  # type: ignore[attr-defined]
    monkeypatch.setitem(sys.modules, "typing_extensions", fake_te)

    assert cast({"req": "7"}, FakeTD) == {"req": 7}
    assert cast({"req": "7", "opt": "ok"}, FakeTD) == {"req": 7, "opt": "ok"}
    _assert_aligned({}, FakeTD, Rule.BASIC, False)
    _assert_aligned({"req": 7, "opt": 123}, FakeTD, Rule.NONE, False)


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

    # SEQ_TO_NAMEDTUPLE (in BASIC)
    assert cast([1, "2"], Coord) == Coord(1, 2)
    assert cast(("3",), Coord) == Coord(3, 0)
    _assert_aligned((1, 2, 3), Coord, Rule.BASIC, False)
    _assert_aligned((), Coord, Rule.BASIC, False)

    # MAP_TO_NAMEDTUPLE (in BASIC)
    assert cast({"x": "5"}, Coord) == Coord(5, 0)
    assert cast(MappingProxyType({"x": "5", "y": "6"}), Coord) == Coord(5, 6)
    _assert_aligned({"y": 6}, Coord, Rule.BASIC, False)

    # ITER_TO_NAMEDTUPLE (in EXTENDED) + exclusions
    assert cast((str(i) for i in (7, 8)), Coord, Rule.EXTENDED) == Coord(7, 8)
    _assert_aligned((i for i in (7, 8)), Coord, Rule.BASIC, False)
    for bad in ("12", b"12", bytearray(b"12"), {"x": 1}):
        with pytest.raises(ValidationError):
            cast(bad, Coord, Rule.ITER_TO_NAMEDTUPLE)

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
    for typ, payload in (
        (UserTD, {"name": "Alice", "age": 30, "extra": 1}),
        (UserDC, {"name": "Alice", "age": 30, "extra": 1}),
        (Coord, {"x": 1, "y": 2, "extra": 3}),
    ):
        _assert_aligned(payload, typ, Rule.BASIC, False)
        _assert_aligned(MappingProxyType(payload), typ, Rule.BASIC, False)
        _assert_aligned(payload, typ, Rule.EXTENDED, False)
        _assert_aligned(MappingProxyType(payload), typ, Rule.EXTENDED, False)
        _assert_aligned(payload, typ, Rule.BASIC | Rule.IGNORE_EXTRA_KEYS, True)
        _assert_aligned(payload, typ, Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS, True)
        _assert_aligned(MappingProxyType(payload), typ, Rule.EXTENDED | Rule.IGNORE_EXTRA_KEYS, True)
        _assert_aligned(payload, typ, Rule.ALL, True)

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
        Rule.BASIC | Rule.ITER_TO_DICT,
        False,
    )

    # First precedence: extra key error fires before field value errors or missing required keys
    for typ, bad_payload in (
        (UserTD, {"age": "not-an-int", "extra": 1}),
        (UserDC, {"age": "not-an-int", "extra": 1}),
        (Coord, {"y": "not-an-int", "extra": 1}),
    ):
        with pytest.raises(ValidationError, match=r"Unexpected key 'extra'"):
            cast(bad_payload, typ, Rule.BASIC)
        with pytest.raises(ValidationError, match=r"Unexpected key 'extra'"):
            cast(MappingProxyType(bad_payload), typ, Rule.BASIC)
