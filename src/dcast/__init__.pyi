from typing import Any, TypeVar, overload

T = TypeVar("T")


class ValidationError(ValueError): ...


def validate(value: object, target: Any, strict: bool = True) -> bool:
    """Return True if value matches target.

    When strict is True, types must match exactly with no coercion.
    """
    ...


@overload
def cast(value: object, target: type[T], strict: bool = True) -> T:
    """Cast value to target, raising ValidationError on mismatch.

    When strict is True, types must match exactly with no coercion.
    """
    ...
@overload
def cast(value: object, target: Any, strict: bool = True) -> Any: ...


class Caster:
    """Pre-configured validator and caster."""

    strict: bool

    def __init__(self, strict: bool = True) -> None: ...
    def validate(self, value: object, target: Any, strict: bool | None = None) -> bool: ...
    @overload
    def cast(self, value: object, target: type[T], strict: bool | None = None) -> T: ...
    @overload
    def cast(self, value: object, target: Any, strict: bool | None = None) -> Any: ...
