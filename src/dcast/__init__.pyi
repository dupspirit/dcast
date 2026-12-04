from collections.abc import Iterable
from enum import IntFlag
from typing import Any, TypeVar, overload

__version__: str

T = TypeVar("T")

RulesInput = int | Iterable[int]


class ValidationError(ValueError): ...


class Rule(IntFlag):
    BOOL_FROM_INT: int
    BOOL_FROM_STR: int
    BOOL_FROM_ANY: int
    INT_FROM_BOOL: int
    INT_FROM_FLOAT_EXACT: int
    INT_FROM_FLOAT_TRUNC: int
    INT_FROM_DECIMAL_EXACT: int
    INT_FROM_DECIMAL_TRUNC: int
    INT_FROM_STR: int
    FLOAT_FROM_INT: int
    FLOAT_FROM_BOOL: int
    FLOAT_FROM_DECIMAL: int
    FLOAT_FROM_STR: int
    COMPLEX_FROM_NUMERIC: int
    COMPLEX_FROM_BOOL: int
    COMPLEX_FROM_STR: int
    STR_FROM_NUMERIC: int
    STR_FROM_BOOL: int
    STR_FROM_BYTES: int
    STR_FROM_UUID: int
    STR_FROM_ANY: int
    BYTES_FROM_BYTEARRAY: int
    BYTES_FROM_MEMORYVIEW: int
    BYTES_FROM_STR: int
    BYTEARRAY_FROM_BYTES: int
    BYTEARRAY_FROM_MEMORYVIEW: int
    BYTEARRAY_FROM_STR: int
    LIST_FROM_TUPLE: int
    LIST_FROM_SET: int
    LIST_FROM_ITER: int
    LIST_FROM_STR: int
    TUPLE_FROM_LIST: int
    TUPLE_FROM_SET: int
    TUPLE_FROM_ITER: int
    TUPLE_FROM_STR: int
    SET_FROM_ANYSET: int
    SET_FROM_SEQ: int
    SET_FROM_ITER: int
    SET_FROM_STR: int
    DICT_FROM_MAP: int
    DICT_FROM_ITER: int
    DATACLASS_FROM_MAP: int
    DATACLASS_FROM_SEQ: int
    DATACLASS_FROM_ITER: int
    ENUM_FROM_VALUE: int
    ENUM_FROM_NAME: int
    NAMEDTUPLE_FROM_MAP: int
    NAMEDTUPLE_FROM_SEQ: int
    NAMEDTUPLE_FROM_ITER: int
    IGNORE_EXTRA_KEYS: int
    DECIMAL_FROM_INT: int
    DECIMAL_FROM_STR: int
    DECIMAL_FROM_FLOAT: int
    DECIMAL_FROM_BOOL: int
    UUID_FROM_STR: int
    UUID_FROM_BYTES: int
    UUID_FROM_INT: int
    PATH_FROM_STR: int
    DATETIME_FROM_STR: int
    DATETIME_FROM_DATE: int
    DATETIME_FROM_TIMESTAMP: int
    DATE_FROM_STR: int
    DATE_FROM_DATETIME: int
    TIME_FROM_STR: int
    TIME_FROM_DATETIME: int
    TIMEDELTA_FROM_NUMERIC: int
    TIMEDELTA_FROM_STR: int

    NONE: int
    BASIC: int
    EXTENDED: int
    UNSAFE: int
    ALL: int


def validate(value: object, target: Any, *, strict: bool = True) -> bool:
    """Return True if value matches the target type.

    target may be a Python type, typing annotation, or dataclass
    (e.g., int, list[str], int | None, User).

    When strict is True, types must match exactly with no coercion.
    When strict is False, checks castability under Rule.BASIC.
    """
    ...


@overload
def datacast(value: object, target: type[T], rules: RulesInput = ...) -> T:
    """Cast value to the target type using the given coercion rules.

    target may be a Python type, typing annotation, or dataclass
    (e.g., int, list[str], int | None, User).
    Raises ValidationError on mismatch unless default is provided.
    """
    ...
@overload
def datacast(value: object, target: type[T], rules: RulesInput = ..., *, default: None) -> T | None: ...
@overload
def datacast(value: object, target: type[T], rules: RulesInput = ..., *, default: T) -> T: ...
@overload
def datacast(value: object, target: type[T], rules: RulesInput = ..., *, default: T | None) -> T | None: ...
@overload
def datacast(value: object, target: Any, rules: RulesInput = ...) -> Any: ...
@overload
def datacast(value: object, target: Any, rules: RulesInput = ..., *, default: Any) -> Any: ...


class Caster:
    """Immutable validator and caster with pre-configured coercion rules."""

    @property
    def rules(self) -> Rule:
        """Read-only Rule bitmask configured on this Caster.

        Numeric bit values are internal and may change across versions;
        use Rule flags in code and rule_names for persistence.
        """
        ...
    @property
    def rule_names(self) -> tuple[str, ...]: ...
    def __init__(self, rules: RulesInput = ...) -> None: ...
    def validate(self, value: object, target: Any) -> bool:
        """Return True if value matches the target type under this Caster's rules.

        target may be a Python type, typing annotation, or dataclass
        (e.g., int, list[str], int | None, User).
        """
        ...
    @overload
    def cast(self, value: object, target: type[T]) -> T:
        """Cast value to the target type under this Caster's rules.

        target may be a Python type, typing annotation, or dataclass
        (e.g., int, list[str], int | None, User).
        Raises ValidationError on mismatch unless default is provided.
        """
        ...
    @overload
    def cast(self, value: object, target: type[T], *, default: None) -> T | None: ...
    @overload
    def cast(self, value: object, target: type[T], *, default: T) -> T: ...
    @overload
    def cast(self, value: object, target: type[T], *, default: T | None) -> T | None: ...
    @overload
    def cast(self, value: object, target: Any) -> Any: ...
    @overload
    def cast(self, value: object, target: Any, *, default: Any) -> Any: ...
