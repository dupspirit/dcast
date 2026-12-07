"""Tests for runtime safety: concurrency, GC of recursive specs, container mutation."""

from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
import gc
from typing import Optional
import weakref

import pytest

from dcast import Rule, cast
from dcast.spec import compile_spec


def test_concurrent_recursive_spec_compilation():
    @dataclass
    class RecNode:
        value: int
        next: Optional["RecNode"] = None

    # Expose RecNode in module globals for get_type_hints resolution on Python 3.10+
    globals()["RecNode"] = RecNode
    try:
        def worker(i: int) -> RecNode:
            return cast({"value": str(i), "next": {"value": str(i + 1)}}, RecNode)

        with ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(worker, range(32)))

        for i, res in enumerate(results):
            assert res == RecNode(i, RecNode(i + 1))
    finally:
        globals().pop("RecNode", None)


def test_recursive_spec_gc_collectible():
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
        cast(raw, list[bool], Rule.ANY_TO_BOOL)
