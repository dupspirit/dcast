from setuptools import Extension, setup

ext_modules = [
    Extension(
        name="dcast._core",
        sources=[
            "csrc/module.c",
            "csrc/spec.c",
            "csrc/rules.c",
            "csrc/error.c",
            "csrc/validate.c",
            "csrc/datacast.c",
            "csrc/caster.c",
        ],
        include_dirs=["csrc"],
        define_macros=[("Py_LIMITED_API", "0x030A0000")],
        py_limited_api=True,
    )
]

setup(
    ext_modules=ext_modules,
    options={"bdist_wheel": {"py_limited_api": "cp310"}},
)
