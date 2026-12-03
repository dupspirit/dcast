from typing import Any, TypeVar, overload

__version__: str

T = TypeVar("T")
D = TypeVar("D")


class ValidationError(ValueError): ...


def validate(value: object, target: Any, *, strict: bool = True) -> bool:
    """Return True if value matches target.

    When strict is True, types must match exactly with no coercion.
    """
    ...


@overload
def datacast(value: object, target: type[T], *, strict: bool = False) -> T:
    """Cast value to target, raising ValidationError on mismatch.

    When strict is True, types must match exactly with no coercion.
    """
    ...
@overload
def datacast(value: object, target: type[T], *, strict: bool = False, default: D) -> T | D: ...
@overload
def datacast(value: object, target: Any, *, strict: bool = False) -> Any: ...
@overload
def datacast(value: object, target: Any, *, strict: bool = False, default: Any) -> Any: ...


class Caster:
    """Pre-configured validator and caster."""

    strict: bool

    def __init__(self, *, strict: bool = True) -> None: ...
    def validate(self, value: object, target: Any, *, strict: bool | None = None) -> bool: ...
    @overload
    def datacast(self, value: object, target: type[T], *, strict: bool | None = None) -> T: ...
    @overload
    def datacast(
        self, value: object, target: type[T], *, strict: bool | None = None, default: D
    ) -> T | D: ...
    @overload
    def datacast(self, value: object, target: Any, *, strict: bool | None = None) -> Any: ...
    @overload
    def datacast(
        self, value: object, target: Any, *, strict: bool | None = None, default: Any
    ) -> Any: ...
