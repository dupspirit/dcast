"""Lightweight Python data validation and conversion."""

from __future__ import annotations

from typing import Any

from dcast._core import ValidationError, datacast, set_compiler, validate
from dcast.spec import compile_spec

set_compiler(compile_spec)

_MISSING = object()


class Caster:
    """Pre-configured validator and caster."""

    __slots__ = ("strict",)

    def __init__(self, *, strict: bool = True) -> None:
        self.strict = bool(strict)

    def validate(self, value: object, target: Any, *, strict: bool | None = None) -> bool:
        """Validate value against target using this Caster's default strictness."""
        return validate(value, target, strict=self.strict if strict is None else strict)

    def datacast(
        self,
        value: object,
        target: Any,
        *,
        strict: bool | None = None,
        default: Any = _MISSING,
    ) -> Any:
        """Cast value to target using this Caster's default strictness."""
        resolved_strict = self.strict if strict is None else strict
        if default is _MISSING:
            return datacast(value, target, strict=resolved_strict)
        return datacast(value, target, strict=resolved_strict, default=default)

    def __repr__(self) -> str:
        return f"Caster(strict={self.strict!r})"


__all__ = ["Caster", "ValidationError", "validate", "datacast"]
