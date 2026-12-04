# Agent Guidelines

- **Keep it robust and straightforward**: Favor simple, direct implementations. Avoid unnecessary abstraction or over-design.
- **CPython `abi3` only**: Target the Python Limited API (`Py_LIMITED_API`) exclusively to keep cross-platform and cross-version maintenance simple.
- **Maintain Python 3.10+ compatibility**: Both `src/` and `tests/` must run on Python 3.10 (the `abi3` wheel test target). Avoid Python 3.11+ APIs or guard them with `sys.version_info` / `pytest.mark.skipif`.
- **Modular structure over OOP**: Organize code into clear, focused modules with well-defined responsibilities rather than heavy class hierarchies. Maintain a clean project structure strictly.
- **Keep `validate` and `datacast` aligned**: `validate(v, T, strict=True)` must match `datacast(v, T, Rule.NONE)`, `validate(v, T, strict=False)` must match `datacast(v, T, Rule.BASIC)`, and `caster.validate(v, T)` must return `True` if and only if `caster.cast(v, T)` succeeds. Never diverge acceptance rules between `validate` and `datacast`.
- **Single source of truth for rules**: Define all `Rule` flags and presets in `csrc/rules.h` (`DCAST_RULE_LIST` / `DCAST_RULES_*`) and export them via `_RULE_DEFS`—never duplicate rule definitions in Python. Keep numeric bit values internal.
- **Preserve core rule invariants**: `bool` is never accepted by `*_FROM_INT` or `*_FROM_NUMERIC` (always opt-in via `*_FROM_BOOL`), and `*_FROM_ITER` excludes `str`, `bytes`, `bytearray`, and `Mapping`.
- **Keep public surface in sync**: Update `src/dcast/__init__.pyi`, `README.md`, and tests whenever changing the C API or `Rule` set, and rebuild before running `pytest`.


