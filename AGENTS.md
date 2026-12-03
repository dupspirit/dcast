# Agent Guidelines

- **Keep it robust and straightforward**: Favor simple, direct implementations. Avoid unnecessary abstraction or over-design.
- **CPython `abi3` only**: Target the Python Limited API (`Py_LIMITED_API`) exclusively to keep cross-platform and cross-version maintenance simple.
- **Modular structure over OOP**: Organize code into clear, focused modules with well-defined responsibilities rather than heavy class hierarchies. Maintain a clean project structure strictly.
- **Keep `validate` and `datacast` aligned**: `validate(value, target, strict=s)` must return `True` if and only if `datacast(value, target, strict=s)` succeeds. Never diverge acceptance rules between `validate` and `datacast`.


