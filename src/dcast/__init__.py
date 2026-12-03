"""Lightweight Python data validation and conversion."""

from __future__ import annotations

from importlib.metadata import PackageNotFoundError, version as _pkg_version
from typing import Any

from dcast._core import ValidationError, datacast, set_compiler, validate
from dcast.spec import compile_spec

try:
    __version__ = _pkg_version("dcast")
except PackageNotFoundError:
    __version__ = "0.0.0"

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


__all__ = ["__version__", "Caster", "ValidationError", "validate", "datacast"]
