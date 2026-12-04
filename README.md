`dcast` is a lightweight Python data validation and casting library with zero external dependencies. It validates and converts values against native Python type annotations and `dataclass` definitions, keeping `validate` and `datacast` strictly aligned so that validation always reflects exact castability.

Instead of relying on hidden heuristics, `dcast` exposes an explicit, composable coercion rule system (`Rule`). Each conversion is an individual `IntFlag` bit (`Rule.<TARGET>_FROM_<SOURCE>`) that can be combined with bitwise operators or chosen from built-in presets (`Rule.NONE`, `Rule.BASIC`, `Rule.EXTENDED`, `Rule.UNSAFE`, `Rule.ALL`). For reusable configurations, `Caster(rules)` stores the compiled rule mask immutably in C so every `.validate()` and `.cast()` call runs with fixed, predictable behavior.

Under the hood, `dcast` is implemented as a CPython Limited API (`Py_LIMITED_API` / `abi3`, Python 3.10+) C extension. Type annotations are compiled once into cached C specifications, and all validation and casting run directly in C using a 128-bit bitmask for rule checks—delivering low overhead and consistent cross-version compatibility without third-party dependencies.

**Key Goals**

- **Fast**: Type annotations are compiled once in Python and executed in C (`Py_LIMITED_API` / `abi3`).
- **Zero dependencies**: Relies only on the Python standard library.
- **Native Python first**: Built around standard Python types and `dataclass`.
- **Simple & predictable**: Minimal surface area with explicit, composable coercion rules (`Rule`).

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
from dcast import validate, datacast, Caster, Rule


@dataclass
class User:
    name: str
    age: int
    tags: list[str] = field(default_factory=list)


# validate is strict by default (exact types required)
validate(User("Alice", 30), User)                        # True
validate({"name": "Alice", "age": 30}, User)             # False
validate({"name": "Alice", "age": "30"}, User, strict=False)  # True

# datacast uses Rule.BASIC by default (safe, predictable coercions)
user = datacast({"name": "Alice", "age": "30"}, User)
# User(name='Alice', age=30, tags=[])

user = datacast(["Bob", "25", ("dev",)], User)
# User(name='Bob', age=25, tags=['dev'])

# Strict casting with Rule.NONE (or custom rule combinations)
datacast(42, int, Rule.NONE)                             # 42
datacast(3.7, int, Rule.BASIC | Rule.INT_FROM_FLOAT_TRUNC)  # 3

# Immutable C-level Caster with pre-configured rules
strict_caster = Caster(Rule.NONE)
strict_caster.validate(User("Alice", 30), User)          # True
strict_caster.cast(User("Alice", 30), User)              # User(name='Alice', age=30, tags=[])

# Invalid input raises ValidationError (subclass of ValueError)
datacast({"name": "Alice", "age": "not-an-int"}, User)
```

## API Reference

### `validate(value, target, *, strict=True) -> bool`

Return `True` if `value` matches the `target` type.

**Parameters**
- `value` (`object`): Input value to check.
- `target` (`type | Any`): Target type, typing annotation, or `dataclass` (e.g., `int`, `list[str]`, `int | None`, `User`).
- `strict` (`bool`, default `True`, keyword-only): When `True`, requires exact types (`Rule.NONE`). When `False`, checks castability under `Rule.BASIC`.

**Returns**
- `bool`: `True` if `value` is valid for the `target` type, otherwise `False`.

**Raises**
- `TypeError`: If `target` is not a supported type.

### `datacast(value, target, rules=Rule.BASIC, *, default=...) -> T`

Cast `value` to the `target` type using the specified coercion rules, constructing containers and `dataclass` instances as needed.

**Parameters**
- `value` (`object`): Input value to cast.
- `target` (`type[T] | Any`): Target type, typing annotation, or `dataclass` (e.g., `int`, `list[str]`, `int | None`, `User`).
- `rules` (`Rule | Iterable[Rule]`, default `Rule.BASIC`): Bitflag mask or iterable of `Rule` flags controlling allowed coercions. Pass `Rule.NONE` (or `()`) for exact-type matching.
- `default` (`T | None`, optional, keyword-only): Value to return instead of raising `ValidationError` when casting fails. Must be `None` or strictly match `target` (`Rule.NONE`); validated eagerly on every call.

**Returns**
- `T` (or `T | None` when `default=None`): The validated or coerced instance of `target`.

**Raises**
- `dcast.ValidationError`: If `value` cannot be cast to `target` and `default` is not provided.
- `TypeError`: If `target` is not a supported type, `rules` has an invalid type, or `default` is neither `None` nor an exact match for `target`.
- `ValueError`: If `rules` contains unknown or out-of-range bits.

### `Caster(rules=Rule.BASIC)`

Immutable C-level validator and caster with pre-configured coercion rules.

**Parameters**
- `rules` (`Rule | Iterable[Rule]`, default `Rule.BASIC`): Coercion rules compiled into the `Caster` instance (cannot be mutated after construction).

**Properties & Methods**
- `rules` (`Rule`, read-only): The `Rule` bitmask configured on this instance. Numeric bit values are internal and may change across versions—use `Rule.*` flags in code and `rule_names` for persistence.
- `rule_names` (`tuple[str, ...]`, read-only): Names of all enabled rules on this instance.
- `validate(value, target) -> bool`: Checks whether `value` matches the `target` type; returns `True` if and only if `self.cast(value, target)` succeeds.
- `cast(value, target, *, default=...) -> T | None`: Casts `value` to the `target` type under `self.rules`. `default`, if provided, must be `None` or strictly match `target` (`Rule.NONE`, validated eagerly; returns `T` when `default: T` and `T | None` when `default=None`).

## Supported Types

`dcast` supports the following native Python types and type annotations:

- **Special**: `Any` / `object` (accepts any value unchanged), `None` / `NoneType` (accepts `None` only), `Annotated[T, ...]` (unwraps metadata), `NewType` (unwraps to supertype), `Literal[...]` (exact type and value match).
- **Primitives**: `bool`, `int`, `float`, `complex`, `str`, `bytes`, `bytearray`.
- **Stdlib Primitives**: `decimal.Decimal`, `uuid.UUID`, `pathlib.Path` / `PurePath`, `datetime.datetime`, `datetime.date`, `datetime.time`, `datetime.timedelta`.
- **Collections**: `list` / `list[T]`, `tuple` / `tuple[T, ...]` / `tuple[T1, T2]` / `tuple[()]`, `set` / `set[T]`, `frozenset` / `frozenset[T]`, `dict` / `dict[K, V]`.
- **Composite**: `Union` / `Optional` / `|` (runs an exact `Rule.NONE` pass across all branches first, then falls back to declared order with active rules), `Enum` (including `IntEnum`, `StrEnum`, `Flag`, `IntFlag`), `TypedDict` (including `total=False`, `Required` / `NotRequired`, and recursive definitions), `NamedTuple` (both `typing.NamedTuple` and `collections.namedtuple`, including defaults and recursive definitions), and `dataclass` (including defaults, `kw_only` fields, and recursive definitions).

`validate` and `datacast` are strictly aligned: `validate(v, T, strict=True)` matches `datacast(v, T, Rule.NONE)`, `validate(v, T, strict=False)` matches `datacast(v, T, Rule.BASIC)`, and `caster.validate(v, T)` always matches `caster.cast(v, T)`.

## Coercion Rules

Coercion behavior is controlled by composable `Rule` (`IntFlag`) bitflags (`Rule.<TARGET>_FROM_<SOURCE>`) and preset bitmasks (`Rule.NONE`, `Rule.BASIC`, `Rule.EXTENDED`, `Rule.UNSAFE`, `Rule.ALL`).

### Rule Invariants

- **`bool` vs `int`**: Because `bool` subclasses `int` in Python, `*_FROM_INT` and `*_FROM_NUMERIC` rules explicitly exclude `bool`. Coercing `bool` is always opt-in via `*_FROM_BOOL`.
- **`*_FROM_ITER` exclusions**: `*_FROM_ITER` rules accept generic iterables (generators, `range`, views, etc.) **excluding `str`, `bytes`, `bytearray`, and `Mapping`**, preventing accidental string splitting or dict key iteration.

### Rule Table

All flags below are members of `Rule` (e.g., `Rule.BOOL_FROM_INT`).

| Target | Rule | Behavior |
|---|---|---|
| **bool** | `BOOL_FROM_INT` | `int` (non-`bool`) `0`/`1` → `False`/`True` |
| | `BOOL_FROM_STR` | Trimmed ASCII case-insensitive `"true"`/`"1"` → `True`, `"false"`/`"0"` → `False` |
| | `BOOL_FROM_ANY` *(unsafe)* | Any object via `bool(value)` |
| **int** | `INT_FROM_BOOL` | `True` → `1`, `False` → `0` |
| | `INT_FROM_FLOAT_EXACT` | Finite whole `float` (`3.0` → `3`; rejects `3.5`, `nan`, `inf`) |
| | `INT_FROM_FLOAT_TRUNC` *(unsafe)* | Any finite `float` truncated toward zero (`3.7` → `3`; rejects `nan`, `inf`) |
| | `INT_FROM_DECIMAL_EXACT` | Finite whole `Decimal` (`Decimal("3.0")` → `3`; rejects `3.5`, `NaN`, `Infinity`) |
| | `INT_FROM_DECIMAL_TRUNC` *(unsafe)* | Any finite `Decimal` truncated toward zero (`Decimal("-3.7")` → `-3`; rejects `NaN`, `Infinity`) |
| | `INT_FROM_STR` | Base-10 integer string via `int(s)` (trimmed) |
| **float** | `FLOAT_FROM_INT` | `int` (non-`bool`) → `float` (rejects overflow) |
| | `FLOAT_FROM_BOOL` | `bool` → `1.0` / `0.0` |
| | `FLOAT_FROM_DECIMAL` | Finite `Decimal` → `float` (rejects `NaN`, `Infinity`, and overflow) |
| | `FLOAT_FROM_STR` | Float string via `float(s)` (trimmed; accepts `"nan"`/`"inf"`) |
| **complex** | `COMPLEX_FROM_NUMERIC` | `int` (non-`bool`), `float`, or finite `Decimal` → `complex(x, 0.0)` |
| | `COMPLEX_FROM_BOOL` | `bool` → `1+0j` / `0+0j` |
| | `COMPLEX_FROM_STR` | Complex string via `complex(s)` (trimmed) |
| **str** | `STR_FROM_NUMERIC` | `int` (non-`bool`), `float`, `complex`, `Decimal` → `str(x)` |
| | `STR_FROM_BOOL` | `bool` → `"True"` / `"False"` |
| | `STR_FROM_BYTES` | `bytes` / `bytearray` → strict UTF-8 decode |
| | `STR_FROM_UUID` | `UUID` → `str(x)` |
| | `STR_FROM_ANY` *(unsafe)* | Any object via `str(value)` |
| **bytes** | `BYTES_FROM_BYTEARRAY` | `bytearray` → `bytes` |
| | `BYTES_FROM_MEMORYVIEW` | `memoryview` → `bytes` (rejects released views) |
| | `BYTES_FROM_STR` | `str` → UTF-8 encode |
| **bytearray** | `BYTEARRAY_FROM_BYTES` | `bytes` → `bytearray` |
| | `BYTEARRAY_FROM_MEMORYVIEW` | `memoryview` → `bytearray` (rejects released views) |
| | `BYTEARRAY_FROM_STR` | `str` → UTF-8 encode |
| **list** | `LIST_FROM_TUPLE` | `tuple` → `list` |
| | `LIST_FROM_SET` | `set` / `frozenset` → `list` |
| | `LIST_FROM_ITER` | Any iterable (excl. `str`, `bytes`, `bytearray`, `Mapping`) → `list` |
| | `LIST_FROM_STR` *(unsafe)* | `str` → `list(s)` (1-char strings) |
| **tuple** *(var & fixed)* | `TUPLE_FROM_LIST` | `list` → `tuple` |
| | `TUPLE_FROM_SET` | `set` / `frozenset` → `tuple` |
| | `TUPLE_FROM_ITER` | Any iterable (excl. `str`, `bytes`, `bytearray`, `Mapping`) → `tuple` |
| | `TUPLE_FROM_STR` *(unsafe)* | `str` → `tuple(s)` (1-char strings) |
| **set / frozenset** | `SET_FROM_ANYSET` | `set` ↔ `frozenset` |
| | `SET_FROM_SEQ` | `list` or `tuple` → `set` / `frozenset` |
| | `SET_FROM_ITER` | Any iterable (excl. `str`, `bytes`, `bytearray`, `Mapping`) → `set` / `frozenset` |
| | `SET_FROM_STR` *(unsafe)* | `str` → `set(s)` / `frozenset(s)` |
| **dict / TypedDict** | `DICT_FROM_MAP` | Any `collections.abc.Mapping` → `dict` |
| | `DICT_FROM_ITER` | Iterable of 2-item `tuple`/`list` pairs (excl. `str`, `bytes`, `bytearray`, `Mapping`) → `dict` |
| **dataclass** | `DATACLASS_FROM_MAP` | `dict` or `Mapping` → dataclass (keyword fields) |
| | `DATACLASS_FROM_SEQ` | `list` or `tuple` → dataclass (positional non-`kw_only` fields) |
| | `DATACLASS_FROM_ITER` | Any iterable (excl. `str`, `bytes`, `bytearray`, `Mapping`) → dataclass (positional non-`kw_only` fields) |
| **Enum** | `ENUM_FROM_VALUE` | Member value via `EnumCls(value)` (for typed enums like `IntEnum`/`StrEnum`, coerces `value` through the mixin type under active rules first) |
| | `ENUM_FROM_NAME` | Member name string via `EnumCls[name]` |
| **NamedTuple** | `NAMEDTUPLE_FROM_MAP` | `dict` or `Mapping` → NamedTuple (keyword fields) |
| | `NAMEDTUPLE_FROM_SEQ` | `list` or `tuple` → NamedTuple (positional fields) |
| | `NAMEDTUPLE_FROM_ITER` | Any iterable (excl. `str`, `bytes`, `bytearray`, `Mapping`) → NamedTuple (positional fields) |
| **Decimal** | `DECIMAL_FROM_INT` | `int` (non-`bool`) → `Decimal(x)` |
| | `DECIMAL_FROM_STR` | Trimmed `str` → `Decimal(s)` (accepts `"NaN"`/`"Infinity"`) |
| | `DECIMAL_FROM_FLOAT` | Finite `float` → `Decimal(str(x))` |
| | `DECIMAL_FROM_BOOL` | `bool` → `Decimal(1)` / `Decimal(0)` |
| **UUID** | `UUID_FROM_STR` | Trimmed `str` → `UUID(s)` |
| | `UUID_FROM_BYTES` | 16-byte `bytes` / `bytearray` → `UUID(bytes=...)` |
| | `UUID_FROM_INT` | 128-bit non-negative `int` (non-`bool`) → `UUID(int=x)` |
| **Path / PurePath** | `PATH_FROM_STR` | `str` → `Path(s)` |
| **datetime** | `DATETIME_FROM_STR` | Trimmed ISO-8601 `str` → `datetime.fromisoformat(s)` |
| | `DATETIME_FROM_DATE` | `date` (non-`datetime`) → naive `datetime(y, m, d)` |
| | `DATETIME_FROM_TIMESTAMP` | Finite `int` / `float` (non-`bool`) → UTC-aware `datetime.fromtimestamp(x, tz=timezone.utc)` |
| **date** | `DATE_FROM_STR` | Trimmed ISO-8601 `str` → `date.fromisoformat(s)` |
| | `DATE_FROM_DATETIME` *(unsafe)* | `datetime` → `x.date()` (drops time & tz) |
| **time** | `TIME_FROM_STR` | Trimmed ISO-8601 `str` → `time.fromisoformat(s)` |
| | `TIME_FROM_DATETIME` *(unsafe)* | `datetime` → `x.time()` (drops date & tz) |
| **timedelta** | `TIMEDELTA_FROM_NUMERIC` | Finite `int`, `float`, or `Decimal` (non-`bool`) seconds → `timedelta(seconds=x)` |
| | `TIMEDELTA_FROM_STR` | Trimmed ISO-8601 duration (excl. `Y`/`M`) or finite numeric seconds `str` → `timedelta` |

#### Policy Flags

| Applies To | Flag | Behavior |
|---|---|---|
| **TypedDict / dataclass / NamedTuple** | `IGNORE_EXTRA_KEYS` | Ignore unknown keys in mapping inputs (otherwise rejected first before field validation) |

### Rule Presets

- **`Rule.NONE`** (`0`): Exact types only (strict mode).
- **`Rule.BASIC`** *(default for `datacast`)*:
  `BOOL_FROM_INT | BOOL_FROM_STR | INT_FROM_FLOAT_EXACT | INT_FROM_DECIMAL_EXACT | INT_FROM_STR | FLOAT_FROM_INT | FLOAT_FROM_STR | COMPLEX_FROM_NUMERIC | COMPLEX_FROM_STR | STR_FROM_BYTES | STR_FROM_UUID | BYTES_FROM_BYTEARRAY | BYTES_FROM_MEMORYVIEW | BYTES_FROM_STR | BYTEARRAY_FROM_BYTES | BYTEARRAY_FROM_MEMORYVIEW | BYTEARRAY_FROM_STR | LIST_FROM_TUPLE | TUPLE_FROM_LIST | SET_FROM_ANYSET | SET_FROM_SEQ | DICT_FROM_MAP | DATACLASS_FROM_MAP | DATACLASS_FROM_SEQ | ENUM_FROM_VALUE | NAMEDTUPLE_FROM_MAP | NAMEDTUPLE_FROM_SEQ | DECIMAL_FROM_INT | DECIMAL_FROM_STR | UUID_FROM_STR | UUID_FROM_BYTES | PATH_FROM_STR | DATETIME_FROM_STR | DATE_FROM_STR | TIME_FROM_STR | TIMEDELTA_FROM_NUMERIC | TIMEDELTA_FROM_STR`
- **`Rule.EXTENDED`**:
  `BASIC | INT_FROM_BOOL | FLOAT_FROM_BOOL | FLOAT_FROM_DECIMAL | COMPLEX_FROM_BOOL | STR_FROM_NUMERIC | STR_FROM_BOOL | LIST_FROM_SET | LIST_FROM_ITER | TUPLE_FROM_SET | TUPLE_FROM_ITER | SET_FROM_ITER | DICT_FROM_ITER | DATACLASS_FROM_ITER | ENUM_FROM_NAME | NAMEDTUPLE_FROM_ITER | DECIMAL_FROM_FLOAT | DECIMAL_FROM_BOOL | UUID_FROM_INT | DATETIME_FROM_DATE | DATETIME_FROM_TIMESTAMP`
- **`Rule.UNSAFE`** *(standalone category mask — does not include `BASIC` or `EXTENDED`; combine as `Rule.BASIC | Rule.UNSAFE` or `Rule.EXTENDED | Rule.UNSAFE`)*:
  `BOOL_FROM_ANY | INT_FROM_FLOAT_TRUNC | INT_FROM_DECIMAL_TRUNC | STR_FROM_ANY | LIST_FROM_STR | TUPLE_FROM_STR | SET_FROM_STR | DATE_FROM_DATETIME | TIME_FROM_DATETIME`
- **`Rule.ALL`** *(all defined coercion rules and policy flags)*:
  `EXTENDED | UNSAFE | IGNORE_EXTRA_KEYS`

## Rule Precedence

Exact type matches always succeed before any coercion rule is consulted. When multiple enabled rules apply to the same input type, the C implementation evaluates them in the following priority order:

### `bool`

Specific rules parse `0`/`1` and `"true"`/`"false"`/`"1"`/`"0"` semantically (e.g., `"false"` → `False`, not `bool("false") == True`). Unmatched values (e.g., `2`, `"yes"`) fall through to `BOOL_FROM_ANY`.

1. `BOOL_FROM_INT` / `BOOL_FROM_STR`
2. `BOOL_FROM_ANY`

### `str`

`bytes` and `bytearray` decode via strict UTF-8 rather than calling `str(b"...")`. Invalid UTF-8 raises `ValidationError` and does **not** fall through to `STR_FROM_ANY`.

1. `STR_FROM_BYTES`
2. `STR_FROM_ANY`

### `int`

Truncation is a strict superset of exact whole-number conversion, so enabling both truncates any finite `float` or `Decimal` toward zero (`3.7` → `3`).

1. `INT_FROM_FLOAT_TRUNC` / `INT_FROM_DECIMAL_TRUNC`
2. `INT_FROM_FLOAT_EXACT` / `INT_FROM_DECIMAL_EXACT`

### `Enum`

Value lookup runs before name lookup. For typed enums with a value mixin (such as `IntEnum`, `StrEnum`, `IntFlag`), `value` is coerced through the mixin type under the active rules before `EnumCls(...)` lookup. If value coercion or lookup fails, `str` inputs fall through to `ENUM_FROM_NAME`.

1. `ENUM_FROM_VALUE`
2. `ENUM_FROM_NAME`
