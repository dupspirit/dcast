"""Tests for public API contracts: defaults, kwargs, unsupported targets, error paths, copy-on-change."""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import TypedDict

import pytest

import dcast
from dcast import Rule, ValidationError, cast, validate


@dataclass
class Point:
    x: int
    y: int = 0


@dataclass
class Node:
    value: int
    children: list[Node] = field(default_factory=list)


def test_cast_default():
    assert cast("abc", int, default=0) == 0
    assert cast("abc", int, Rule.BASIC, default=None) is None
    assert cast(42, int, default=0) == 42
    assert cast("42", int, Rule.BASIC, default=0) == 42
    assert cast(None, str, default="fallback") == "fallback"
    assert cast({"y": 2}, Point, default=None) is None
    assert cast({"y": 2}, Point, default=Point(0, 0)) == Point(0, 0)
    assert cast("bad", list[int], default=[1, 2]) == [1, 2]
    assert cast(object(), int | str, default="ok") == "ok"

    # default must be keyword-only
    with pytest.raises(TypeError):
        cast("abc", int, Rule.BASIC, 0)  # type: ignore[misc]

    # Invalid typ still raises TypeError even when default is provided
    with pytest.raises(TypeError):
        cast(1, range, default=None)

    # default is eagerly and strictly validated (must be None or exact typ)
    with pytest.raises(TypeError):
        cast(42, int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        cast("abc", int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        cast(42, int, default=True)
    with pytest.raises(TypeError):
        cast([1], list[int], default=(1,))
    with pytest.raises(TypeError):
        cast([1], list[int], default=["1"])
    with pytest.raises(TypeError):
        cast(Point(1, 2), Point, default={"x": 0, "y": 0})  # type: ignore[call-overload]


def test_obj_typ_keyword_arguments():
    assert validate(obj=42, typ=int) is True
    assert validate(obj="42", typ=int, rules=Rule.BASIC) is True
    assert cast(obj="42", typ=int) == 42
    assert cast(obj="bad", typ=int, default=0) == 0

    caster = dcast.Caster(Rule.BASIC)
    assert caster.validate(obj="42", typ=int) is True
    assert caster.cast(obj="42", typ=int) == 42
    assert caster.cast(obj="bad", typ=int, default=0) == 0

    with pytest.raises(TypeError):
        validate(value=42, target=int)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        cast(value="42", target=int)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        caster.validate(value="42", target=int)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        caster.cast(value="42", target=int)  # type: ignore[call-arg]


def test_unsupported_target():
    with pytest.raises(TypeError):
        validate(1, range)
    with pytest.raises(TypeError):
        cast(1, range)


def test_error_messages_and_paths():
    # Root mismatch includes value repr
    with pytest.raises(ValidationError, match=r"^Expected int, got str \('abc'\)$"):
        cast("abc", int)

    # Sequence index tracking (list, variadic tuple, fixed tuple, iterable)
    with pytest.raises(
        ValidationError, match=r"^At \[2\]: Expected int, got str \('bad'\)$"
    ):
        cast([1, "2", "bad"], list[int])

    with pytest.raises(
        ValidationError, match=r"^At \[1\]: Expected int, got str \('x'\)$"
    ):
        cast((1, "x"), tuple[int, ...])

    with pytest.raises(
        ValidationError, match=r"^At \[1\]: Expected str, got list \(\[\]\)$"
    ):
        cast((1, []), tuple[int, str])

    with pytest.raises(
        ValidationError,
        match=r"^At \[0\]: Expected tuple of length 2, got length 3$",
    ):
        cast([(1, 2, 3)], list[tuple[int, int]])

    with pytest.raises(
        ValidationError, match=r"^At \[1\]: Expected int, got str \('bad'\)$"
    ):
        cast((x for x in [1, "bad"]), list[int], Rule.EXTENDED)

    # Mapping value vs key failure
    with pytest.raises(
        ValidationError, match=r"^At \['b'\]: Expected int, got str \('bad'\)$"
    ):
        cast({"a": 1, "b": "bad"}, dict[str, int])

    with pytest.raises(
        ValidationError,
        match=r"^At \[key 'bad'\]: Expected int, got str \('bad'\)$",
    ):
        cast({"bad": "v"}, dict[int, str])

    # Set item failure
    with pytest.raises(
        ValidationError, match=r"^At <item>: Expected int, got str \('x'\)$"
    ):
        cast({"x"}, set[int])

    # Dataclass field, nested path, positional sequence, missing field, wrong root type
    with pytest.raises(
        ValidationError,
        match=r"^At children\[0\]\.children\[1\]\.value: Expected int, got str \('bad'\)$",
    ):
        cast(
            {"value": 1, "children": [{"value": 2, "children": [{"value": 3}, {"value": "bad"}]}]},
            Node,
        )

    with pytest.raises(
        ValidationError, match=r"^At \[1\]: Missing required field 'x'$"
    ):
        cast([{"x": 1}, {"y": 2}], list[Point])

    with pytest.raises(
        ValidationError, match=r"^At y: Expected int, got str \('bad'\)$"
    ):
        cast([1, "bad"], Point)

    with pytest.raises(
        ValidationError, match=r"^Expected Point, got int \(123\)$"
    ):
        cast(123, Point)

    # Union formats member types
    with pytest.raises(
        ValidationError,
        match=r"^At \[0\]: Expected int \| None, got str \('abc'\)$",
    ):
        cast(["abc"], list[int | None])

    # Long value repr is truncated
    long_str = "a" * 200
    with pytest.raises(ValidationError) as exc_info:
        cast(long_str, int)
    msg = str(exc_info.value)
    assert msg.startswith("Expected int, got str ('aaaa")
    assert msg.endswith("...)")
    assert len(msg) < 120

    # Broken __repr__ falls back safely
    class BrokenRepr:
        def __repr__(self) -> str:
            raise RuntimeError("boom")

    with pytest.raises(
        ValidationError,
        match=r"^Expected int, got BrokenRepr \(<unprintable BrokenRepr>\)$",
    ):
        cast(BrokenRepr(), int)

    # Deep nesting (> inline capacity of 16) expands path buffer cleanly
    nested: dict = {"value": "bad"}
    for _ in range(20):
        nested = {"value": 1, "children": [nested]}
    with pytest.raises(ValidationError) as exc_info:
        cast(nested, Node)
    expected_path = ".".join(["children[0]"] * 20) + ".value"
    assert str(exc_info.value) == f"At {expected_path}: Expected int, got str ('bad')"


def test_copy_on_change_across_rules():
    class TD(TypedDict):
        a: int
        b: list[str]

    @dataclass
    class Box:
        items: list[int]
        meta: dict[str, int]
        init_count: int = field(default=0, init=False)

        def __post_init__(self) -> None:
            self.init_count += 1

    for rules in (Rule.NONE, Rule.BASIC):
        lst = [1, 2, 3]
        assert cast(lst, list[int], rules) is lst
        assert cast(lst, list, rules) is lst

        tup = (1, 2)
        assert cast(tup, tuple[int, ...], rules) is tup
        assert cast(tup, tuple[int, int], rules) is tup
        assert cast((), tuple[()], rules) is ()

        s = {1, 2}
        assert cast(s, set[int], rules) is s
        fs = frozenset({1, 2})
        assert cast(fs, frozenset[int], rules) is fs

        d = {"a": 1, "b": 2}
        assert cast(d, dict[str, int], rules) is d
        assert cast(d, dict, rules) is d

        td = {"a": 1, "b": ["x"]}
        assert cast(td, TD, rules) is td

        box = Box([1, 2], {"k": 3})
        out_box = cast(box, Box, rules)
        assert out_box is box
        assert box.init_count == 1

        # Union exact pass preserves identity
        assert cast(lst, list[str] | list[int], rules) is lst

    # Coercion allocates a new container / record
    raw_list = [1, "2"]
    cast_list = cast(raw_list, list[int], Rule.BASIC)
    assert cast_list == [1, 2] and cast_list is not raw_list

    raw_dict = {"a": "1"}
    cast_dict = cast(raw_dict, dict[str, int], Rule.BASIC)
    assert cast_dict == {"a": 1} and cast_dict is not raw_dict

    # TypedDict with IGNORE_EXTRA_KEYS must return a new dict when extra keys are dropped
    raw_td = {"a": 1, "b": ["x"], "extra": 99}
    cast_td = cast(raw_td, TD, Rule.BASIC | Rule.IGNORE_EXTRA_KEYS)
    assert cast_td == {"a": 1, "b": ["x"]}
    assert cast_td is not raw_td
