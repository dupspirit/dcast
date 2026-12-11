/* CPython abi3 module entrypoint for dcast._core. */
#include <Python.h>

#include "cast.h"
#include "caster.h"
#include "rules.h"
#include "spec.h"
#include "validate.h"

static PyMethodDef dcast_methods[] = {
    {"validate", (PyCFunction)dcast_py_validate, METH_VARARGS | METH_KEYWORDS,
     "validate(obj, typ, rules=Rule.NONE)\n--\n\n"
     "Return True if obj matches typ using the given coercion rules.\n\n"
     "Defaults to Rule.NONE (exact types only)."},
    {"cast", (PyCFunction)dcast_py_cast, METH_VARARGS | METH_KEYWORDS,
     "cast(obj, typ, rules=Rule.BASIC, *, default=...)\n--\n\n"
     "Cast obj to typ using the given coercion rules.\n\n"
     "Raises ValidationError on mismatch unless default is provided."},
    {"set_compiler", dcast_py_set_compiler, METH_O,
     "Register the Python spec compiler callable."},
    {"set_rule_type", dcast_py_set_rule_type, METH_O,
     "Register the Python Rule IntFlag type."},
    {"spec_primitive", dcast_py_spec_primitive, METH_O,
     "Create a primitive Spec."},
    {"spec_list", dcast_py_spec_list, METH_O,
     "Create a list Spec."},
    {"spec_tuple_var", dcast_py_spec_tuple_var, METH_O,
     "Create a variadic tuple Spec."},
    {"spec_tuple_fixed", dcast_py_spec_tuple_fixed, METH_O,
     "Create a fixed-length tuple Spec."},
    {"spec_set", dcast_py_spec_set, METH_O,
     "Create a set Spec."},
    {"spec_frozenset", dcast_py_spec_frozenset, METH_O,
     "Create a frozenset Spec."},
    {"spec_dict", dcast_py_spec_dict, METH_VARARGS,
     "Create a dict Spec."},
    {"spec_union", dcast_py_spec_union, METH_O,
     "Create a union Spec."},
    {"spec_dataclass_new", dcast_py_spec_dataclass_new, METH_O,
     "Allocate an empty dataclass Spec."},
    {"spec_dataclass_set_fields", dcast_py_spec_dataclass_set_fields, METH_VARARGS,
     "Populate fields on a dataclass Spec."},
    {"spec_literal", dcast_py_spec_literal, METH_O,
     "Create a Literal Spec."},
    {"spec_enum", dcast_py_spec_enum, METH_VARARGS,
     "Create an Enum Spec."},
    {"spec_typeddict_new", dcast_py_spec_typeddict_new, METH_O,
     "Allocate an empty TypedDict Spec."},
    {"spec_typeddict_set_fields", dcast_py_spec_typeddict_set_fields, METH_VARARGS,
     "Populate fields on a TypedDict Spec."},
    {"spec_namedtuple_new", dcast_py_spec_namedtuple_new, METH_O,
     "Allocate an empty NamedTuple Spec."},
    {"spec_namedtuple_set_fields", dcast_py_spec_namedtuple_set_fields, METH_VARARGS,
     "Populate fields on a NamedTuple Spec."},
    {"spec_stdlib", dcast_py_spec_stdlib, METH_VARARGS,
     "Create a stdlib primitive Spec."},
    {"spec_constrained", dcast_py_spec_constrained, METH_VARARGS,
     "Create a constrained Spec."},
    {NULL, NULL, 0, NULL},
};

static struct PyModuleDef dcast_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "solidtape.casting._core",
    .m_doc = "C core for solidtape.casting.",
    .m_size = -1,
    .m_methods = dcast_methods,
};

PyMODINIT_FUNC
PyInit__core(void)
{
    PyObject *module = PyModule_Create(&dcast_module);
    if (module == NULL) {
        return NULL;
    }
    if (dcast_spec_init(module) < 0 ||
        dcast_rules_init(module) < 0 ||
        dcast_caster_init(module) < 0 ||
        dcast_cast_init() < 0) {
        Py_DECREF(module);
        return NULL;
    }
    return module;
}
