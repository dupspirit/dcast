"""Tests for dcast.cast."""

from __future__ import annotations

from dataclasses import dataclass, field
from types import MappingProxyType
from typing import Any, Optional, Tuple

import pytest

import dcast
from dcast import Rule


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
    assert dcast.cast(None, None, Rule.NONE) is None
    assert dcast.cast(True, bool, Rule.NONE) is True
    assert dcast.cast(42, int, Rule.NONE) == 42
    assert dcast.cast(3.14, float, Rule.NONE) == 3.14
    assert dcast.cast("hi", str, Rule.NONE) == "hi"
    sentinel = object()
    assert dcast.cast(sentinel, Any, Rule.NONE) is sentinel

    assert issubclass(dcast.ValidationError, ValueError)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("123", int, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(True, int, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(1, float, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(1, bool, Rule.NONE)


def test_primitives_basic():
    # Rule.BASIC is the default for cast
    assert dcast.cast("123", int) == 123
    assert dcast.cast("123", int, Rule.BASIC) == 123
    assert dcast.cast(4.0, int) == 4
    with pytest.raises(dcast.ValidationError):
        dcast.cast(True, int)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(4.5, int)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("abc", int)

    assert dcast.cast(1, bool) is True
    assert dcast.cast(0, bool) is False
    assert dcast.cast(" True ", bool) is True
    assert dcast.cast("false", bool) is False
    assert dcast.cast("\u00a0true\u3000", bool) is True
    assert dcast.cast("\vfalse\f", bool) is False
    assert dcast.validate("\u20031\u00a0", bool, Rule.STR_TO_BOOL) is True
    with pytest.raises(dcast.ValidationError):
        dcast.cast(2, bool)

    assert dcast.cast(42, float) == 42.0
    assert dcast.cast("3.5", float) == 3.5
    with pytest.raises(dcast.ValidationError):
        dcast.cast(True, float)

    assert dcast.cast(b"hello", str) == "hello"
    assert dcast.cast(bytearray(b"caf\xc3\xa9"), str) == "café"
    with pytest.raises(dcast.ValidationError):
        dcast.cast(123, str)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(b"\xff\xfe", str)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(bytearray(b"\xff"), str)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(b"hello", str, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(None, str)


def test_cast_default():
    assert dcast.cast("abc", int, default=0) == 0
    assert dcast.cast("abc", int, Rule.BASIC, default=None) is None
    assert dcast.cast(42, int, default=0) == 42
    assert dcast.cast("42", int, Rule.BASIC, default=0) == 42
    assert dcast.cast(None, str, default="fallback") == "fallback"
    assert dcast.cast({"y": 2}, Point, default=None) is None
    assert dcast.cast({"y": 2}, Point, default=Point(0, 0)) == Point(0, 0)
    assert dcast.cast("bad", list[int], default=[1, 2]) == [1, 2]
    assert dcast.cast(object(), int | str, default="ok") == "ok"

    # default must be keyword-only
    with pytest.raises(TypeError):
        dcast.cast("abc", int, Rule.BASIC, 0)  # type: ignore[misc]

    # Invalid typ still raises TypeError even when default is provided
    with pytest.raises(TypeError):
        dcast.cast(1, range, default=None)

    # default is eagerly and strictly validated (must be None or exact typ)
    with pytest.raises(TypeError):
        dcast.cast(42, int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        dcast.cast("abc", int, default="0")  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        dcast.cast(42, int, default=True)
    with pytest.raises(TypeError):
        dcast.cast([1], list[int], default=(1,))
    with pytest.raises(TypeError):
        dcast.cast([1], list[int], default=["1"])
    with pytest.raises(TypeError):
        dcast.cast(Point(1, 2), Point, default={"x": 0, "y": 0})  # type: ignore[call-overload]


def test_obj_typ_keyword_arguments():
    assert dcast.validate(obj=42, typ=int) is True
    assert dcast.validate(obj="42", typ=int, rules=Rule.BASIC) is True
    assert dcast.cast(obj="42", typ=int) == 42
    assert dcast.cast(obj="bad", typ=int, default=0) == 0

    caster = dcast.Caster(Rule.BASIC)
    assert caster.validate(obj="42", typ=int) is True
    assert caster.cast(obj="42", typ=int) == 42
    assert caster.cast(obj="bad", typ=int, default=0) == 0

    with pytest.raises(TypeError):
        dcast.validate(value=42, target=int)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        dcast.cast(value="42", target=int)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        caster.validate(value="42", target=int)  # type: ignore[call-arg]
    with pytest.raises(TypeError):
        caster.cast(value="42", target=int)  # type: ignore[call-arg]


def test_containers_and_unions():
    raw = [1, 2, 3]
    out = dcast.cast(raw, list[int])
    assert out == [1, 2, 3]
    assert out is raw

    coerced = dcast.cast([1, "2", 3], list[int])
    assert coerced == [1, 2, 3]

    assert dcast.cast(("1", "2"), list[int]) == [1, 2]
    assert dcast.cast({b"1": ["10", None]}, dict[str, list[Optional[int]]]) == {
        "1": [10, None]
    }

    # Exact pass runs first in unions, so int stays int even when str is listed first.
    assert dcast.cast(42, str | int) == 42
    assert type(dcast.cast(42, str | int)) is int
    assert dcast.cast("42", int | str) == "42"
    assert dcast.cast(3.0, int | None) == 3

    with pytest.raises(dcast.ValidationError):
        dcast.cast({"a": "bad"}, dict[str, int])


def test_bytes_bytearray_complex():
    assert dcast.cast(b"hi", bytes, Rule.NONE) == b"hi"
    assert dcast.cast(bytearray(b"hi"), bytes) == b"hi"
    assert dcast.cast("café", bytes) == "café".encode("utf-8")
    with pytest.raises(dcast.ValidationError):
        dcast.cast("hi", bytes, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("\ud800", bytes)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(3, bytes)

    assert dcast.cast(bytearray(b"hi"), bytearray, Rule.NONE) == bytearray(b"hi")
    res_ba = dcast.cast(b"hi", bytearray)
    assert res_ba == bytearray(b"hi") and type(res_ba) is bytearray
    assert dcast.cast("café", bytearray) == bytearray("café".encode("utf-8"))
    with pytest.raises(dcast.ValidationError):
        dcast.cast(b"hi", bytearray, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("\ud800", bytearray)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(3, bytearray)

    assert dcast.cast(1 + 2j, complex, Rule.NONE) == 1 + 2j
    assert dcast.cast(42, complex) == 42 + 0j
    assert dcast.cast(3.5, complex) == 3.5 + 0j
    assert dcast.cast("1-2j", complex) == 1 - 2j
    with pytest.raises(dcast.ValidationError):
        dcast.cast(42, complex, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(True, complex)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("bad", complex)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(10**400, complex)


def test_tuples_sets_frozensets():
    assert dcast.cast((1, "a"), tuple, Rule.NONE) == (1, "a")
    assert dcast.cast([1, "a"], Tuple) == (1, "a")
    assert dcast.cast(["1", "2"], tuple[int, ...]) == (1, 2)
    assert dcast.cast(["1", b"2"], tuple[int, str]) == (1, "2")
    assert dcast.cast([], tuple[()]) == ()
    assert dcast.cast((), Tuple[()], Rule.NONE) == ()
    with pytest.raises(dcast.ValidationError):
        dcast.cast([1, 2], tuple[int, ...], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast((1,), tuple[int, str], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("ab", tuple[str, ...])

    s = dcast.cast(["1", "2", "1"], set[int])
    assert s == {1, 2} and type(s) is set
    assert dcast.cast(frozenset({1, 2}), set[int]) == {1, 2}
    assert dcast.cast([[1, 2]], set[tuple[int, ...]]) == {(1, 2)}
    with pytest.raises(dcast.ValidationError):
        dcast.cast([1, 2], set[int], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([[1]], set)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([[1]], set[list[int]])

    fs = dcast.cast(["1", "2"], frozenset[int])
    assert fs == frozenset({1, 2}) and type(fs) is frozenset
    assert dcast.cast({1, 2}, frozenset[int]) == frozenset({1, 2})
    with pytest.raises(dcast.ValidationError):
        dcast.cast({1, 2}, frozenset[int], Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([[1]], frozenset)


def test_unsupported_target():
    with pytest.raises(TypeError):
        dcast.cast(1, range)


def test_dataclass_mapping_and_instance():
    assert dcast.cast({"x": 1, "y": 2}, Point) == Point(1, 2)
    assert dcast.cast({"x": 5}, Point) == Point(5, 0)
    assert dcast.cast({"x": "5", "y": "6"}, Point) == Point(5, 6)
    assert dcast.cast(MappingProxyType({"x": 3, "y": 4}), Point) == Point(3, 4)

    with pytest.raises(dcast.ValidationError):
        dcast.cast({"x": 1, "y": 2}, Point, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(MappingProxyType({"x": 3, "y": 4}), Point, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast({"y": 2}, Point)

    # Valid instance returned directly; dirty instance coerced when rules allow
    p = Point(1, 2)
    assert dcast.cast(p, Point, Rule.NONE) is p
    dirty = Point("1", "2")  # type: ignore[arg-type]
    assert dcast.cast(dirty, Point) == Point(1, 2)
    with pytest.raises(dcast.ValidationError):
        dcast.cast(dirty, Point, Rule.NONE)


def test_dataclass_sequence_and_recursive():
    assert dcast.cast([1, 2], Point) == Point(1, 2)
    assert dcast.cast(("7",), Point) == Point(7, 0)

    with pytest.raises(dcast.ValidationError):
        dcast.cast([1, 2], Point, Rule.NONE)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([1, 2, 3], Point)
    with pytest.raises(dcast.ValidationError):
        dcast.cast("12", Point)
    with pytest.raises(dcast.ValidationError):
        dcast.cast([1], KwPoint)

    # Recursive dataclass + fresh default_factory per instance
    a = dcast.cast({"value": 1, "children": [{"value": "2"}]}, Node)
    b = dcast.cast({"value": 10}, Node)
    assert a == Node(1, [Node(2, [])])
    assert b == Node(10, [])
    assert a.children is not b.children


def test_caster():
    basic = dcast.Caster()
    assert basic.rules == Rule.BASIC
    assert repr(basic) == "Caster(Rule.BASIC)"
    assert basic.validate("42", int) is True
    assert basic.cast(["1", "2"], Point) == Point(1, 2)

    strict_caster = dcast.Caster(Rule.NONE)
    assert strict_caster.rules == Rule.NONE
    assert repr(strict_caster) == "Caster(Rule.NONE)"
    assert strict_caster.rule_names == ()
    assert strict_caster.validate("42", int) is False
    with pytest.raises(dcast.ValidationError):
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


def test_error_messages_and_paths():
    # Root mismatch includes value repr
    with pytest.raises(dcast.ValidationError, match=r"^Expected int, got str \('abc'\)$"):
        dcast.cast("abc", int)

    # Sequence index tracking (list, variadic tuple, fixed tuple, iterable)
    with pytest.raises(
        dcast.ValidationError, match=r"^At \[2\]: Expected int, got str \('bad'\)$"
    ):
        dcast.cast([1, "2", "bad"], list[int])

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Expected int, got str \('x'\)$"
    ):
        dcast.cast((1, "x"), tuple[int, ...])

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Expected str, got list \(\[\]\)$"
    ):
        dcast.cast((1, []), tuple[int, str])

    with pytest.raises(
        dcast.ValidationError,
        match=r"^At \[0\]: Expected tuple of length 2, got length 3$",
    ):
        dcast.cast([(1, 2, 3)], list[tuple[int, int]])

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Expected int, got str \('bad'\)$"
    ):
        dcast.cast((x for x in [1, "bad"]), list[int], Rule.EXTENDED)

    # Mapping value vs key failure
    with pytest.raises(
        dcast.ValidationError, match=r"^At \['b'\]: Expected int, got str \('bad'\)$"
    ):
        dcast.cast({"a": 1, "b": "bad"}, dict[str, int])

    with pytest.raises(
        dcast.ValidationError,
        match=r"^At \[key 'bad'\]: Expected int, got str \('bad'\)$",
    ):
        dcast.cast({"bad": "v"}, dict[int, str])

    # Set item failure
    with pytest.raises(
        dcast.ValidationError, match=r"^At <item>: Expected int, got str \('x'\)$"
    ):
        dcast.cast({"x"}, set[int])

    # Dataclass field, nested path, positional sequence, missing field, wrong root type
    with pytest.raises(
        dcast.ValidationError,
        match=r"^At children\[0\]\.children\[1\]\.value: Expected int, got str \('bad'\)$",
    ):
        dcast.cast(
            {"value": 1, "children": [{"value": 2, "children": [{"value": 3}, {"value": "bad"}]}]},
            Node,
        )

    with pytest.raises(
        dcast.ValidationError, match=r"^At \[1\]: Missing required field 'x'$"
    ):
        dcast.cast([{"x": 1}, {"y": 2}], list[Point])

    with pytest.raises(
        dcast.ValidationError, match=r"^At y: Expected int, got str \('bad'\)$"
    ):
        dcast.cast([1, "bad"], Point)

    with pytest.raises(
        dcast.ValidationError, match=r"^Expected Point, got int \(123\)$"
    ):
        dcast.cast(123, Point)

    # Union formats member types
    with pytest.raises(
        dcast.ValidationError,
        match=r"^At \[0\]: Expected int \| None, got str \('abc'\)$",
    ):
        dcast.cast(["abc"], list[int | None])

    # Long value repr is truncated
    long_str = "a" * 200
    with pytest.raises(dcast.ValidationError) as exc_info:
        dcast.cast(long_str, int)
    msg = str(exc_info.value)
    assert msg.startswith("Expected int, got str ('aaaa")
    assert msg.endswith("...)")
    assert len(msg) < 120

    # Broken __repr__ falls back safely
    class BrokenRepr:
        def __repr__(self) -> str:
            raise RuntimeError("boom")

    with pytest.raises(
        dcast.ValidationError,
        match=r"^Expected int, got BrokenRepr \(<unprintable BrokenRepr>\)$",
    ):
        dcast.cast(BrokenRepr(), int)

    # Deep nesting (> inline capacity of 16) expands path buffer cleanly
    nested: dict = {"value": "bad"}
    for _ in range(20):
        nested = {"value": 1, "children": [nested]}
    with pytest.raises(dcast.ValidationError) as exc_info:
        dcast.cast(nested, Node)
    expected_path = ".".join(["children[0]"] * 20) + ".value"
    assert str(exc_info.value) == f"At {expected_path}: Expected int, got str ('bad')"


def test_copy_on_change_across_rules():
    from typing import TypedDict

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
        assert dcast.cast(lst, list[int], rules) is lst
        assert dcast.cast(lst, list, rules) is lst

        tup = (1, 2)
        assert dcast.cast(tup, tuple[int, ...], rules) is tup
        assert dcast.cast(tup, tuple[int, int], rules) is tup
        assert dcast.cast((), tuple[()], rules) is ()

        s = {1, 2}
        assert dcast.cast(s, set[int], rules) is s
        fs = frozenset({1, 2})
        assert dcast.cast(fs, frozenset[int], rules) is fs

        d = {"a": 1, "b": 2}
        assert dcast.cast(d, dict[str, int], rules) is d
        assert dcast.cast(d, dict, rules) is d

        td = {"a": 1, "b": ["x"]}
        assert dcast.cast(td, TD, rules) is td

        box = Box([1, 2], {"k": 3})
        out_box = dcast.cast(box, Box, rules)
        assert out_box is box
        assert box.init_count == 1

        # Union exact pass preserves identity
        assert dcast.cast(lst, list[str] | list[int], rules) is lst

    # Coercion allocates a new container / record
    raw_list = [1, "2"]
    cast_list = dcast.cast(raw_list, list[int], Rule.BASIC)
    assert cast_list == [1, 2] and cast_list is not raw_list

    raw_dict = {"a": "1"}
    cast_dict = dcast.cast(raw_dict, dict[str, int], Rule.BASIC)
    assert cast_dict == {"a": 1} and cast_dict is not raw_dict

    # TypedDict with IGNORE_EXTRA_KEYS must return a new dict when extra keys are dropped
    raw_td = {"a": 1, "b": ["x"], "extra": 99}
    cast_td = dcast.cast(raw_td, TD, Rule.BASIC | Rule.IGNORE_EXTRA_KEYS)
    assert cast_td == {"a": 1, "b": ["x"]}
    assert cast_td is not raw_td


def test_concurrent_recursive_spec_compilation():
    from concurrent.futures import ThreadPoolExecutor

    @dataclass
    class RecNode:
        value: int
        next: Optional["RecNode"] = None

    # Expose RecNode in module globals for get_type_hints resolution on Python 3.10+
    globals()["RecNode"] = RecNode
    try:
        def worker(i: int) -> RecNode:
            return dcast.cast({"value": str(i), "next": {"value": str(i + 1)}}, RecNode)

        with ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(worker, range(32)))

        for i, res in enumerate(results):
            assert res == RecNode(i, RecNode(i + 1))
    finally:
        globals().pop("RecNode", None)


def test_recursive_spec_gc_collectible():
    import gc
    import weakref
    from dcast.spec import compile_spec

    @dataclass
    class LocalNode:
        value: int
        # Use PEP 604 union so Python 3.10's typing._tp_cache does not retain LocalNode.
        child: LocalNode | None = None

    globals()["LocalNode"] = LocalNode
    try:
        spec = compile_spec(LocalNode)
        ref = weakref.ref(LocalNode)
        del spec, LocalNode
    finally:
        globals().pop("LocalNode", None)

    gc.collect()
    assert ref() is None


def test_container_mutation_during_cast_is_safe():
    # Mutating the input list while casting an element must not crash (borrowed-ref safety).
    raw: list = []

    class Mutator:
        def __bool__(self) -> bool:
            raw.clear()
            return True

    raw.extend([Mutator(), 1])
    with pytest.raises(IndexError):
        dcast.cast(raw, list[bool], Rule.ANY_TO_BOOL)

