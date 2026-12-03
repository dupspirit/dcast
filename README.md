`dcast` is a Lightweight Python data validation and casting library built as a CPython (`abi3`) C extension with zero external dependencies. `dcast` focuses on validating and casting native Python types—with first-class support for `dataclass`.

**Key Goals**

- **Fast**: Type annotations are compiled once in Python and executed in C (`Py_LIMITED_API` / `abi3`).
- **Zero dependencies**: Relies only on the Python standard library.
- **Native Python first**: Built around standard Python types and `dataclass`.
- **Simple & predictable**: Minimal surface area with clear strict vs. non-strict behavior.

*Built with assistance from GitHub Copilot and Gemini.*

## Installation

Requires Python 3.10+.

```bash
pip install dcast
```

To build from source (requires a C compiler):

```bash
pip install -e ".[dev]"
```

## Quick Start

```python
from dataclasses import dataclass, field
from dcast import validate, datacast, Caster


@dataclass
class User:
    name: str
    age: int
    tags: list[str] = field(default_factory=list)


# validate is strict by default (exact types required)
validate({"name": "Alice", "age": 30}, User)          # True
validate({"name": "Alice", "age": "30"}, User)        # False

# datacast is non-strict by default (coerces safe conversions)
user = datacast({"name": "Alice", "age": "30"}, User)
# User(name='Alice', age=30, tags=[])

user = datacast(["Bob", "25", ("dev",)], User)
# User(name='Bob', age=25, tags=['dev'])

# Reusable strict caster (avoids repeating strict=True)
strict_caster = Caster(strict=True)
user = strict_caster.datacast({"name": "Alice", "age": 30}, User)
# User(name='Alice', age=30, tags=[])

# Invalid input raises ValidationError (subclass of ValueError)
datacast({"name": "Alice", "age": "not-an-int"}, User)
```

## Features

### `validate(value, target, *, strict=True) -> bool`

Return `True` if `value` matches `target`.

**Parameters**
- `value` (`object`): Input value to check.
- `target` (`Any`): Target type annotation or `dataclass`.
- `strict` (`bool`, default `True`, keyword-only): Require exact types with no coercion.

**Returns**
- `bool`: `True` if `value` is valid for `target`, otherwise `False`.

**Raises**
- `TypeError`: If `target` is not a supported type.

### `datacast(value, target, *, strict=False, default=...) -> T`

Cast `value` to `target`, constructing containers and `dataclass` instances as needed.

**Parameters**
- `value` (`object`): Input value to cast.
- `target` (`type[T] | Any`): Target type annotation or `dataclass`.
- `strict` (`bool`, default `False`, keyword-only): Require exact types with no coercion.
- `default` (`D`, optional, keyword-only): Value to return instead of raising `ValidationError` when casting fails.

**Returns**
- `T` (or `D` if casting fails and `default` is provided): The validated or coerced instance of `target`.

**Raises**
- `dcast.ValidationError`: If `value` cannot be cast to `target` and `default` is not provided.
- `TypeError`: If `target` is not a supported type.

### `Caster(*, strict=True)`

Reusable validator and caster with pre-configured defaults.

**Parameters**
- `strict` (`bool`, default `True`, keyword-only): Default strictness used by `.validate()` and `.datacast()`.

**Methods**
- `validate(value, target, *, strict=None) -> bool`: Calls `dcast.validate` with `self.strict` unless `strict` is overridden.
- `datacast(value, target, *, strict=None, default=...) -> T`: Calls `dcast.datacast` with `self.strict` unless `strict` is overridden.

## Supported Types & Coercion Rules

`validate` and `datacast` share the same acceptance rules: `validate(value, target, strict=s)` is `True` if and only if `datacast(value, target, strict=s)` succeeds. Strict mode (default for `validate`) requires exact types with no coercion; non-strict mode (default for `datacast`) enables predictable, unambiguous conversions.

### Primitives

#### `Any` / `object`

Same whether **strict is true** or **strict is false**: accepts any value unchanged.

#### `None` / `NoneType`

Same whether **strict is true** or **strict is false**: accepts `None` only.

#### `bool`

When **strict is true**, only `bool` (`True` / `False`) is accepted.

When **strict is false**, accepts `int` values `0` and `1` (other integers fail) and case-insensitive strings `"true"`, `"false"`, `"1"`, `"0"` with surrounding ASCII whitespace trimmed (other strings such as `"yes"` fail).

#### `int`

When **strict is true**, only `int` is accepted (`bool` is excluded).

When **strict is false**, `bool` converts to `1`/`0`, finite whole `float` values convert to `int` (`3.0` → `3`, while `3.5`, `inf`, and `nan` fail), and integer strings are parsed via `int(s)`.

#### `float`

When **strict is true**, only `float` is accepted.

When **strict is false**, `int` (excluding `bool`, rejecting values that overflow `float`) and numeric strings parsed via `float(s)` are converted to `float`.

#### `complex`

When **strict is true**, only `complex` is accepted.

When **strict is false**, `float`, `int` (excluding `bool`, rejecting values that overflow `float`), and strings parsed via `complex(s)` are converted to `complex`.

#### `str`

When **strict is true**, only `str` is accepted.

When **strict is false**, `int` (including `bool`) and `float` are converted via `str()`, and `bytes`/`bytearray` are decoded as strict UTF-8 (invalid UTF-8 fails).

#### `bytes`

When **strict is true**, only `bytes` is accepted.

When **strict is false**, `bytearray` is copied to `bytes`, and `str` is encoded as UTF-8 (unencodable surrogates fail).

#### `bytearray`

When **strict is true**, only `bytearray` is accepted.

When **strict is false**, `bytes` is copied to `bytearray`, and `str` is encoded as UTF-8 (unencodable surrogates fail).

### Collections

#### `list` / `list[T]`

When **strict is true**, only `list` is accepted, with every item validated strictly against `T`.

When **strict is false**, accepts `list` or `tuple` (not `str`, `bytes`, or arbitrary iterables) and coerces each item against `T`.

#### `tuple` / `tuple[T, ...]` / `tuple[T1, T2]` / `tuple[()]`

When **strict is true**, only `tuple` is accepted, enforcing item types and exact length for fixed-length tuples.

When **strict is false**, accepts `tuple` or `list` and coerces each item, while still enforcing exact length for fixed-length tuples.

#### `set` / `set[T]` & `frozenset` / `frozenset[T]`

When **strict is true**, requires the exact container type (`set` vs `frozenset`), with every item validated strictly against `T`.

When **strict is false**, accepts `set`, `frozenset`, `list`, or `tuple` and coerces each item against `T`; fails if any resulting item is unhashable.

#### `dict` / `dict[K, V]`

When **strict is true**, only `dict` is accepted, with keys and values validated strictly against `K` and `V`.

When **strict is false**, still requires a `dict` at the outer level, but coerces keys against `K` and values against `V`.

### Composite Types

#### `Union` / `Optional` / `|`

When **strict is true**, tries branches in declared order and returns the first strict match.

When **strict is false**, runs a strict pass across all branches first and only falls back to a non-strict pass in declared order if none matched strictly—so `datacast(42, str | int, strict=False)` keeps `42` as `int` instead of coercing it to `"42"`.

#### `dataclass`

When **strict is true**, accepts an existing instance (validating its fields and returning the instance unchanged when no field changes), a `dict`, or any `collections.abc.Mapping` keyed by field name. Fields with defaults may be omitted.

When **strict is false**, additionally accepts a `list` or `tuple` mapped positionally to non-`kw_only` fields (extra items or missing required `kw_only` fields fail), and coerces each field value according to its type. Recursive definitions (e.g. `Node.children: list[Node]`) are supported.
