"""Compile Python type annotations into flat C Spec objects."""

from __future__ import annotations

import dataclasses
import enum
import sys
import types
import typing
from typing import (
    Annotated,
    Any,
    Literal,
    NewType,
    Tuple,
    Union,
    get_args,
    get_origin,
    get_type_hints,
    is_typeddict,
)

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

# Active composite targets being compiled, used to break self-referential cycles.
_compiling: dict[type, _core.Spec] = {}

_REQUIRED = getattr(typing, "Required", None)
_NOT_REQUIRED = getattr(typing, "NotRequired", None)


def _is_namedtuple_type(target: Any) -> bool:
    if not (isinstance(target, type) and issubclass(target, tuple)):
        return False
    fields = getattr(target, "_fields", None)
    return isinstance(fields, tuple) and all(isinstance(f, str) for f in fields)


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


def _compile_typeddict(target: type) -> _core.Spec:
    if target in _compiling:
        return _compiling[target]

    spec = _core.spec_typeddict_new(target)
    _compiling[target] = spec
    try:
        # include_extras=True preserves Required/NotRequired even under PEP 563.
        hints = get_type_hints(target, include_extras=True)
        required_keys = getattr(target, "__required_keys__", frozenset())
        optional_keys = getattr(target, "__optional_keys__", frozenset())
        all_keys = list(hints.keys())
        for key in required_keys | optional_keys:
            if key not in hints:
                all_keys.append(key)

        field_entries = []
        for key in all_keys:
            field_type = hints.get(key, Any)
            is_required = key in required_keys
            while True:
                origin = get_origin(field_type)
                if _REQUIRED is not None and origin is _REQUIRED:
                    is_required = True
                    req_args = get_args(field_type)
                    field_type = req_args[0] if req_args else Any
                elif _NOT_REQUIRED is not None and origin is _NOT_REQUIRED:
                    is_required = False
                    req_args = get_args(field_type)
                    field_type = req_args[0] if req_args else Any
                elif origin is Annotated:
                    ann_args = get_args(field_type)
                    field_type = ann_args[0] if ann_args else Any
                else:
                    break
            field_spec = compile_spec(field_type)
            field_entries.append((key, field_spec, is_required))
        _core.spec_typeddict_set_fields(spec, tuple(field_entries))
    finally:
        _compiling.pop(target, None)
    return spec


def _compile_namedtuple(target: type) -> _core.Spec:
    if target in _compiling:
        return _compiling[target]

    spec = _core.spec_namedtuple_new(target)
    _compiling[target] = spec
    try:
        hints = get_type_hints(target)
        defaults = getattr(target, "_field_defaults", {})
        field_entries = []
        for name in target._fields:
            field_type = hints.get(name, Any)
            field_spec = compile_spec(field_type)
            field_entries.append((name, field_spec, name in defaults))
        _core.spec_namedtuple_set_fields(spec, tuple(field_entries))
    finally:
        _compiling.pop(target, None)
    return spec


def _compile_stdlib(target: type) -> _core.Spec | None:
    mod = sys.modules.get("decimal")
    if mod is not None and issubclass(target, mod.Decimal):
        return _core.spec_stdlib(_core.SPEC_DECIMAL, target)

    mod = sys.modules.get("uuid")
    if mod is not None and issubclass(target, mod.UUID):
        return _core.spec_stdlib(_core.SPEC_UUID, target)

    mod = sys.modules.get("pathlib")
    if mod is not None and issubclass(target, mod.PurePath):
        return _core.spec_stdlib(_core.SPEC_PATH, target)

    mod = sys.modules.get("datetime")
    if mod is not None:
        if issubclass(target, mod.datetime):
            return _core.spec_stdlib(_core.SPEC_DATETIME, target, mod.date, mod.timezone.utc)
        if issubclass(target, mod.date):
            return _core.spec_stdlib(_core.SPEC_DATE, target, mod.datetime)
        if issubclass(target, mod.time):
            return _core.spec_stdlib(_core.SPEC_TIME, target, mod.datetime)
        if issubclass(target, mod.timedelta):
            return _core.spec_stdlib(_core.SPEC_TIMEDELTA, target)

    return None


def compile_spec(target: Any) -> _core.Spec:
    """Resolve a Python type annotation into a compiled C Spec."""
    if isinstance(target, _core.Spec):
        return target

    if isinstance(target, NewType):
        return compile_spec(target.__supertype__)

    try:
        if target in _PRIMITIVES:
            return _PRIMITIVES[target]
    except TypeError:
        pass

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

    if isinstance(target, type) and issubclass(target, enum.Enum):
        value_spec = None
        for base in target.__mro__[1:]:
            if base is object or issubclass(base, enum.Enum):
                continue
            try:
                value_spec = compile_spec(base)
            except TypeError:
                pass
            break
        return _core.spec_enum(target, value_spec)

    if is_typeddict(target):
        return _compile_typeddict(target)

    if _is_namedtuple_type(target):
        return _compile_namedtuple(target)

    if isinstance(target, type):
        stdlib_spec = _compile_stdlib(target)
        if stdlib_spec is not None:
            return stdlib_spec

    origin = get_origin(target)
    args = get_args(target)

    if origin is Annotated:
        if not args:
            raise TypeError(f"Unsupported target type: {target!r}")
        return compile_spec(args[0])

    if origin is Literal:
        if not args:
            raise TypeError(f"Unsupported target type: {target!r}")
        return _core.spec_literal(args)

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
