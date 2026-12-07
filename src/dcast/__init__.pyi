from collections.abc import Iterable
from enum import IntFlag
from typing import Any, TypeVar, overload

__version__: str

T = TypeVar("T")

RulesInput = int | Iterable[int]


class ValidationError(ValueError): ...


class Rule(IntFlag):
    INT_TO_BOOL: int
    STR_TO_BOOL: int
    ANY_TO_BOOL: int
    BOOL_TO_INT: int
    FLOAT_TO_INT_EXACT: int
    FLOAT_TO_INT_TRUNC: int
    DECIMAL_TO_INT_EXACT: int
    DECIMAL_TO_INT_TRUNC: int
    STR_TO_INT: int
    INT_TO_FLOAT: int
    BOOL_TO_FLOAT: int
    DECIMAL_TO_FLOAT: int
    STR_TO_FLOAT: int
    NUMERIC_TO_COMPLEX: int
    BOOL_TO_COMPLEX: int
    STR_TO_COMPLEX: int
    NUMERIC_TO_STR: int
    BOOL_TO_STR: int
    BYTES_TO_STR: int
    UUID_TO_STR: int
    ANY_TO_STR: int
    BYTEARRAY_TO_BYTES: int
    MEMORYVIEW_TO_BYTES: int
    STR_TO_BYTES: int
    BYTES_TO_BYTEARRAY: int
    MEMORYVIEW_TO_BYTEARRAY: int
    STR_TO_BYTEARRAY: int
    TUPLE_TO_LIST: int
    SET_TO_LIST: int
    ITER_TO_LIST: int
    STR_TO_LIST: int
    LIST_TO_TUPLE: int
    SET_TO_TUPLE: int
    ITER_TO_TUPLE: int
    STR_TO_TUPLE: int
    SET_TO_FROZENSET: int
    FROZENSET_TO_SET: int
    SEQ_TO_SET: int
    ITER_TO_SET: int
    STR_TO_SET: int
    MAP_TO_DICT: int
    ITER_TO_DICT: int
    MAP_TO_DATACLASS: int
    SEQ_TO_DATACLASS: int
    ITER_TO_DATACLASS: int
    VALUE_TO_ENUM: int
    NAME_TO_ENUM: int
    MAP_TO_NAMEDTUPLE: int
    SEQ_TO_NAMEDTUPLE: int
    ITER_TO_NAMEDTUPLE: int
    IGNORE_EXTRA_KEYS: int
    INT_TO_DECIMAL: int
    STR_TO_DECIMAL: int
    FLOAT_TO_DECIMAL: int
    BOOL_TO_DECIMAL: int
    STR_TO_UUID: int
    BYTES_TO_UUID: int
    INT_TO_UUID: int
    STR_TO_PATH: int
    STR_TO_DATETIME: int
    DATE_TO_DATETIME: int
    TIMESTAMP_TO_DATETIME: int
    STR_TO_DATE: int
    DATETIME_TO_DATE: int
    STR_TO_TIME: int
    DATETIME_TO_TIME: int
    NUMERIC_TO_TIMEDELTA: int
    STR_TO_TIMEDELTA: int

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
def cast(value: object, target: type[T], rules: RulesInput = ...) -> T:
    """Cast value to the target type using the given coercion rules.

    target may be a Python type, typing annotation, or dataclass
    (e.g., int, list[str], int | None, User).
    Raises ValidationError on mismatch unless default is provided.
    """
    ...
@overload
def cast(value: object, target: type[T], rules: RulesInput = ..., *, default: None) -> T | None: ...
@overload
def cast(value: object, target: type[T], rules: RulesInput = ..., *, default: T) -> T: ...
@overload
def cast(value: object, target: type[T], rules: RulesInput = ..., *, default: T | None) -> T | None: ...
@overload
def cast(value: object, target: Any, rules: RulesInput = ...) -> Any: ...
@overload
def cast(value: object, target: Any, rules: RulesInput = ..., *, default: Any) -> Any: ...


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
