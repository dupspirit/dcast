"""Compile Python type annotations into flat C Spec objects."""

from __future__ import annotations

import dataclasses
import types
from typing import Any, Tuple, Union, get_args, get_origin, get_type_hints

from dcast import _core

_SPEC_ANY = _core.spec_primitive(_core.SPEC_ANY)
_SPEC_NONE = _core.spec_primitive(_core.SPEC_NONE)
_SPEC_BOOL = _core.spec_primitive(_core.SPEC_BOOL)
_SPEC_INT = _core.spec_primitive(_core.SPEC_INT)
_SPEC_FLOAT = _core.spec_primitive(_core.SPEC_FLOAT)
_SPEC_STR = _core.spec_primitive(_core.SPEC_STR)
_SPEC_BYTES = _core.spec_primitive(_core.SPEC_BYTES)
_SPEC_BYTEARRAY = _core.spec_primitive(_core.SPEC_BYTEARRAY)
_SPEC_COMPLEX = _core.spec_primitive(_core.SPEC_COMPLEX)

_PRIMITIVES: dict[Any, Any] = {
    Any: _SPEC_ANY,
    object: _SPEC_ANY,
    None: _SPEC_NONE,
    types.NoneType: _SPEC_NONE,
    bool: _SPEC_BOOL,
    int: _SPEC_INT,
    float: _SPEC_FLOAT,
    str: _SPEC_STR,
    bytes: _SPEC_BYTES,
    bytearray: _SPEC_BYTEARRAY,
    complex: _SPEC_COMPLEX,
}

# Active dataclass targets being compiled, used to break self-referential cycles.
_compiling: dict[type, _core.Spec] = {}


def _compile_dataclass(target: type) -> _core.Spec:
    if target in _compiling:
        return _compiling[target]

    spec = _core.spec_dataclass_new(target)
    _compiling[target] = spec
    try:
        hints = get_type_hints(target)
        field_entries = []
        for field in dataclasses.fields(target):
            if not field.init:
                continue
            field_type = hints.get(field.name, Any)
            field_spec = compile_spec(field_type)
            has_default = (
                field.default is not dataclasses.MISSING
                or field.default_factory is not dataclasses.MISSING
            )
            field_entries.append((field.name, field_spec, has_default, field.kw_only))
        _core.spec_dataclass_set_fields(spec, tuple(field_entries))
    finally:
        _compiling.pop(target, None)
    return spec


def compile_spec(target: Any) -> _core.Spec:
    """Resolve a Python type annotation into a compiled C Spec."""
    if isinstance(target, _core.Spec):
        return target

    if target in _PRIMITIVES:
        return _PRIMITIVES[target]

    if target is list:
        return _core.spec_list(_SPEC_ANY)

    if target is tuple:
        return _core.spec_tuple_var(_SPEC_ANY)

    if target is set:
        return _core.spec_set(_SPEC_ANY)

    if target is frozenset:
        return _core.spec_frozenset(_SPEC_ANY)

    if target is dict:
        return _core.spec_dict(_SPEC_ANY, _SPEC_ANY)

    if dataclasses.is_dataclass(target) and isinstance(target, type):
        return _compile_dataclass(target)

    origin = get_origin(target)
    args = get_args(target)

    if origin is list:
        item_spec = compile_spec(args[0]) if args else _SPEC_ANY
        return _core.spec_list(item_spec)

    if origin is tuple:
        if target is Tuple:
            return _core.spec_tuple_var(_SPEC_ANY)
        # Python 3.10 returns ((),) for tuple[()]; 3.11+ returns ().
        if not args or args == ((),):
            return _core.spec_tuple_fixed(())
        if len(args) == 2 and args[1] is Ellipsis:
            return _core.spec_tuple_var(compile_spec(args[0]))
        return _core.spec_tuple_fixed(tuple(compile_spec(arg) for arg in args))

    if origin is set:
        item_spec = compile_spec(args[0]) if args else _SPEC_ANY
        return _core.spec_set(item_spec)

    if origin is frozenset:
        item_spec = compile_spec(args[0]) if args else _SPEC_ANY
        return _core.spec_frozenset(item_spec)

    if origin is dict:
        if len(args) == 2:
            return _core.spec_dict(compile_spec(args[0]), compile_spec(args[1]))
        return _core.spec_dict(_SPEC_ANY, _SPEC_ANY)

    if origin is Union or origin is types.UnionType:
        return _core.spec_union(tuple(compile_spec(arg) for arg in args))

    raise TypeError(f"Unsupported target type: {target!r}")
