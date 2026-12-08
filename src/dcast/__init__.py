"""Lightweight Python data validation and conversion."""

from __future__ import annotations

from enum import IntFlag
from importlib.metadata import PackageNotFoundError, version as _pkg_version

from dcast._core import (
    _RULE_DEFS,
    Caster,
    ValidationError,
    cast,
    set_compiler,
    set_rule_type,
    validate,
)
from dcast.constraints import (
    Ge,
    Gt,
    Le,
    Lt,
    MaxLen,
    MinLen,
    Pattern,
    Predicate,
)
from dcast.spec import compile_spec

try:
    __version__ = _pkg_version("dcast")
except PackageNotFoundError:
    __version__ = "0.0.0"

Rule = IntFlag("Rule", _RULE_DEFS)

set_compiler(compile_spec)
set_rule_type(Rule)

__all__ = [
    "__version__",
    "Caster",
    "Rule",
    "ValidationError",
    "MinLen",
    "MaxLen",
    "Gt",
    "Ge",
    "Lt",
    "Le",
    "Pattern",
    "Predicate",
    "validate",
    "cast",
]
