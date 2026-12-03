# dcast

A Lightweight Python data validation and casting library built as a CPython (`abi3`) C extension with zero external dependencies.

When full-featured frameworks like `pydantic` are heavier than needed, `dcast` focuses on validating and casting native Python types—with first-class support for `dataclass`.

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


# Strict by default (exact types required)
validate({"name": "Alice", "age": 30}, User)          # True
validate({"name": "Alice", "age": "30"}, User)        # False

user = datacast({"name": "Alice", "age": 30}, User)
# User(name='Alice', age=30, tags=[])

# Reusable non-strict caster (avoids repeating strict=False)
lax = Caster(strict=False)
user = lax.datacast({"name": "Alice", "age": "30"}, User)
# User(name='Alice', age=30, tags=[])

user = lax.datacast(["Bob", "25", ("dev",)], User)
# User(name='Bob', age=25, tags=['dev'])

# Invalid input raises ValidationError (subclass of ValueError)
lax.datacast({"name": "Alice", "age": "not-an-int"}, User, strict=False)
```

## Features

### `dcast.validate(value, target, strict=True) -> bool`

Return `True` if `value` matches `target`.

**Parameters**
- `value` (`object`): Input value to check.
- `target` (`Any`): Target type annotation or `dataclass`.
- `strict` (`bool`, default `True`): Require exact types with no coercion.

**Returns**
- `bool`: `True` if `value` is valid for `target`, otherwise `False`.

**Raises**
- `TypeError`: If `target` is not a supported type.

---

### `dcast.datacast(value, target, strict=True, *, default=...) -> T`

Cast `value` to `target`, constructing containers and `dataclass` instances as needed.

**Parameters**
- `value` (`object`): Input value to cast.
- `target` (`type[T] | Any`): Target type annotation or `dataclass`.
- `strict` (`bool`, default `True`): Require exact types with no coercion.
- `default` (`D`, optional, keyword-only): Value to return instead of raising `ValidationError` when casting fails.

**Returns**
- `T` (or `D` if casting fails and `default` is provided): The validated or coerced instance of `target`.

**Raises**
- `dcast.ValidationError`: If `value` cannot be cast to `target` and `default` is not provided.
- `TypeError`: If `target` is not a supported type.

---

### `dcast.Caster(strict=True)`

Reusable validator and caster with pre-configured defaults.

**Parameters**
- `strict` (`bool`, default `True`): Default strictness used by `.validate()` and `.datacast()`.

**Methods**
- `validate(value, target, strict=None) -> bool`: Calls `dcast.validate` with `self.strict` unless `strict` is overridden.
- `datacast(value, target, strict=None, *, default=...) -> T`: Calls `dcast.datacast` with `self.strict` unless `strict` is overridden.

## Supported Types & Coercion Rules

| Target | `strict=True` | `strict=False` |
| --- | --- | --- |
| `Any` / `object` | Any value | Any value |
| `None` / `NoneType` | `None` only | `None` only |
| `bool` | `bool` only | `bool`, `0`/`1`, `"true"`/`"false"`/`"1"`/`"0"` |
| `int` | `int` (excludes `bool`) | `int`, `bool`, whole `float` (`3.0`), integer `str` |
| `float` | `float` only | `float`, `int` (excludes `bool`), numeric `str` |
| `complex` | `complex` only | `complex`, `float`, `int` (excludes `bool`), numeric `str` |
| `str` | `str` only | `str`, `int`, `float`, `bool`, UTF-8 `bytes`/`bytearray` |
| `bytes` | `bytes` only | `bytes`, `bytearray`, UTF-8 `str` |
| `bytearray` | `bytearray` only | `bytearray`, `bytes`, UTF-8 `str` |
| `list` / `list[T]` | `list` with matching items | `list` or `tuple` with castable items |
| `tuple` / `tuple[T, ...]` / `tuple[T1, T2]` / `tuple[()]` | `tuple` with matching items/length | `tuple` or `list` with castable items/length |
| `set` / `set[T]` | `set` with matching items | `set`, `frozenset`, `list`, or `tuple` with hashable castable items |
| `frozenset` / `frozenset[T]` | `frozenset` with matching items | `frozenset`, `set`, `list`, or `tuple` with hashable castable items |
| `dict` / `dict[K, V]` | `dict` with matching entries | `dict` with castable entries |
| `Union` / `Optional` / `\|` | First matching branch | Strict pass first, then non-strict pass |
| `dataclass` | Instance or `dict` / `Mapping` | Instance, `dict` / `Mapping`, or `list` / `tuple` |

Recursive `dataclass` definitions (e.g. `Node.children: list[Node]`) are supported.

## Key Goals

- **Fast**: Type annotations are compiled once in Python and executed in C (`Py_LIMITED_API` / `abi3`).
- **Zero dependencies**: Relies only on the Python standard library.
- **Native Python first**: Built around standard Python types and `dataclass`.
- **Simple & predictable**: Minimal surface area with clear strict vs. non-strict behavior.
