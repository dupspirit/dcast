"""Tests for collection types: list, tuple, set, frozenset, dict."""

from __future__ import annotations

from collections import OrderedDict
from types import MappingProxyType
from typing import Optional, Tuple

import pytest

from dcast import Rule, ValidationError, cast, validate


def test_lists_and_dicts():
    assert validate([1, 2, 3], list) is True
    assert validate([1, 2, 3], list[int]) is True
    assert validate([1, "2"], list[int]) is False
    assert validate([1, "2"], list[int], Rule.BASIC) is True
    assert validate((1, 2), list[int]) is False
    assert validate((1, 2), list[int], Rule.BASIC) is True

    raw = [1, 2, 3]
    out = cast(raw, list[int])
    assert out == [1, 2, 3]
    assert out is raw

    assert cast([1, "2", 3], list[int]) == [1, 2, 3]
    assert cast(("1", "2"), list[int]) == [1, 2]

    assert validate({"a": 1}, dict) is True
    assert validate({"a": [1, None]}, dict[str, list[Optional[int]]]) is True
    assert validate({"a": [1, "x"]}, dict[str, list[Optional[int]]]) is False
    assert validate({"a": [1, "2"]}, dict[str, list[int | None]], Rule.BASIC) is True
    assert cast({b"1": ["10", None]}, dict[str, list[Optional[int]]]) == {
        "1": [10, None]
    }

    with pytest.raises(ValidationError):
        cast({"a": "bad"}, dict[str, int])


def test_tuples():
    # bare & variadic tuple
    assert validate((1, "a"), tuple) is True
    assert validate((1, "a"), Tuple) is True
    assert validate([1, "a"], tuple) is False
    assert validate([1, "a"], tuple, Rule.BASIC) is True
    assert validate("ab", tuple, Rule.BASIC) is False
    assert validate((1, 2), tuple[int, ...]) is True
    assert validate((1, "2"), tuple[int, ...]) is False
    assert validate([1, "2"], tuple[int, ...], Rule.BASIC) is True

    assert cast((1, "a"), tuple, Rule.NONE) == (1, "a")
    assert cast([1, "a"], Tuple) == (1, "a")
    assert cast(["1", "2"], tuple[int, ...]) == (1, 2)

    # fixed-length & empty tuple
    assert validate((1, "a"), tuple[int, str]) is True
    assert validate((1,), tuple[int, str]) is False
    assert validate((1, "a", 3), tuple[int, str]) is False
    assert validate(["1", b"2"], tuple[int, str], Rule.BASIC) is True
    assert validate((), tuple[()]) is True
    assert validate((), Tuple[()]) is True
    assert validate([], tuple[()], Rule.BASIC) is True
    assert validate((1,), tuple[()]) is False

    assert cast(["1", b"2"], tuple[int, str]) == (1, "2")
    assert cast([], tuple[()]) == ()
    assert cast((), Tuple[()], Rule.NONE) == ()

    with pytest.raises(ValidationError):
        cast([1, 2], tuple[int, ...], Rule.NONE)
    with pytest.raises(ValidationError):
        cast((1,), tuple[int, str], Rule.NONE)
    with pytest.raises(ValidationError):
        cast("ab", tuple[str, ...])


def test_sets_and_frozensets():
    # set
    assert validate({1, 2}, set) is True
    assert validate(frozenset({1, 2}), set) is False
    assert validate([1, 2], set) is False
    assert validate(frozenset({1, 2}), set, Rule.BASIC) is True
    assert validate([1, "2"], set[int], Rule.BASIC) is True
    assert validate("abc", set[str], Rule.BASIC) is False
    assert validate([[1]], set, Rule.BASIC) is False
    assert validate([[1]], set[list[int]], Rule.BASIC) is False
    assert validate([], set[list[int]], Rule.BASIC) is True
    assert validate([[1, 2]], set[tuple[int, ...]], Rule.BASIC) is True

    s = cast(["1", "2", "1"], set[int])
    assert s == {1, 2} and type(s) is set
    assert cast(frozenset({1, 2}), set[int]) == {1, 2}
    assert cast([[1, 2]], set[tuple[int, ...]]) == {(1, 2)}
    with pytest.raises(ValidationError):
        cast([1, 2], set[int], Rule.NONE)
    with pytest.raises(ValidationError):
        cast([[1]], set)
    with pytest.raises(ValidationError):
        cast([[1]], set[list[int]])

    # frozenset
    assert validate(frozenset({1, 2}), frozenset) is True
    assert validate({1, 2}, frozenset) is False
    assert validate({1, "2"}, frozenset[int], Rule.BASIC) is True
    assert validate(("1", "2"), frozenset[int], Rule.BASIC) is True
    assert validate("abc", frozenset[str], Rule.BASIC) is False
    assert validate([[1]], frozenset, Rule.BASIC) is False

    fs = cast(["1", "2"], frozenset[int])
    assert fs == frozenset({1, 2}) and type(fs) is frozenset
    assert cast({1, 2}, frozenset[int]) == frozenset({1, 2})
    with pytest.raises(ValidationError):
        cast({1, 2}, frozenset[int], Rule.NONE)
    with pytest.raises(ValidationError):
        cast([[1]], frozenset)


def test_collection_rules_and_iter_exclusions():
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
