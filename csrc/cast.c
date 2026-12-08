#include "cast_internal.h"
#include "constraints.h"
#include "validate.h"

#include <math.h>

PyObject *dcast_str_decimal_mod = NULL;
PyObject *dcast_str_Decimal_cls = NULL;
PyObject *dcast_str_uuid_mod = NULL;
PyObject *dcast_str_UUID_cls = NULL;
PyObject *dcast_str_datetime_mod = NULL;
PyObject *dcast_str_datetime_cls = NULL;

int
dcast_cast_init(void)
{
    dcast_str_decimal_mod = PyUnicode_InternFromString("decimal");
    dcast_str_Decimal_cls = PyUnicode_InternFromString("Decimal");
    dcast_str_uuid_mod = PyUnicode_InternFromString("uuid");
    dcast_str_UUID_cls = PyUnicode_InternFromString("UUID");
    dcast_str_datetime_mod = PyUnicode_InternFromString("datetime");
    dcast_str_datetime_cls = PyUnicode_InternFromString("datetime");
    if (dcast_str_decimal_mod == NULL || dcast_str_Decimal_cls == NULL ||
        dcast_str_uuid_mod == NULL || dcast_str_UUID_cls == NULL ||
        dcast_str_datetime_mod == NULL || dcast_str_datetime_cls == NULL) {
        Py_CLEAR(dcast_str_decimal_mod);
        Py_CLEAR(dcast_str_Decimal_cls);
        Py_CLEAR(dcast_str_uuid_mod);
        Py_CLEAR(dcast_str_UUID_cls);
        Py_CLEAR(dcast_str_datetime_mod);
        Py_CLEAR(dcast_str_datetime_cls);
        return -1;
    }
    return 0;
}

static inline int
is_known_builtin_exact(PyObject *obj)
{
    return obj == Py_None ||
           dcast_is_bool(obj) ||
           PyUnicode_CheckExact(obj) ||
           PyLong_CheckExact(obj) ||
           PyFloat_CheckExact(obj) ||
           PyComplex_CheckExact(obj) ||
           PyBytes_CheckExact(obj) ||
           PyByteArray_CheckExact(obj) ||
           PyList_CheckExact(obj) ||
           PyTuple_CheckExact(obj) ||
           PyDict_CheckExact(obj) ||
           PySet_CheckExact(obj) ||
           PyFrozenSet_CheckExact(obj);
}

int
dcast_is_stdlib_instance(PyObject *obj, PyObject *mod_key, PyObject *cls_key)
{
    if (is_known_builtin_exact(obj)) {
        return 0;
    }
    PyObject *mod = PyImport_GetModule(mod_key);
    if (mod == NULL) {
        return PyErr_Occurred() ? -1 : 0;
    }
    PyObject *cls = PyObject_GetAttr(mod, cls_key);
    Py_DECREF(mod);
    if (cls == NULL) {
        if (PyErr_ExceptionMatches(PyExc_AttributeError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    int is_inst = PyObject_IsInstance(obj, cls);
    Py_DECREF(cls);
    return is_inst;
}

int
dcast_decimal_is_finite(PyObject *obj)
{
    PyObject *fin = PyObject_CallMethod(obj, "is_finite", NULL);
    if (fin == NULL) {
        return -1;
    }
    int res = PyObject_IsTrue(fin);
    Py_DECREF(fin);
    return res;
}

/*
 * Convert a Decimal instance to a finite Python float.
 * Returns a new float reference on success, or NULL with no exception set
 * if non-finite or overflowing to inf (exception set only on unexpected error).
 */
PyObject *
dcast_decimal_to_finite_float(PyObject *obj)
{
    int fin = dcast_decimal_is_finite(obj);
    if (fin <= 0) {
        return NULL;
    }
    PyObject *converted = PyNumber_Float(obj);
    if (converted == NULL) {
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
        }
        return NULL;
    }
    double d = PyFloat_AsDouble(converted);
    if (d == -1.0 && PyErr_Occurred()) {
        Py_DECREF(converted);
        return NULL;
    }
    if (!isfinite(d)) {
        Py_DECREF(converted);
        return NULL;
    }
    return converted;
}

PyObject *
dcast_call_kwargs(PyObject *cls, PyObject *kwargs)
{
    PyObject *empty_args = PyTuple_New(0);
    if (empty_args == NULL) {
        return NULL;
    }
    PyObject *instance = PyObject_Call(cls, empty_args, kwargs);
    Py_DECREF(empty_args);
    return instance;
}

/*
 * Returns an iterator for generic iterables (excluding str, bytes, bytearray,
 * dict, and Mapping). Returns NULL with no exception set if excluded or not
 * iterable; returns NULL with an exception set on unexpected Python errors.
 */
PyObject *
dcast_get_generic_iter(PyObject *obj)
{
    if (PyUnicode_Check(obj) || PyBytes_Check(obj) ||
        PyByteArray_Check(obj) || PyDict_Check(obj)) {
        return NULL;
    }
    if (!PyList_Check(obj) && !PyTuple_Check(obj) && !PyAnySet_Check(obj)) {
        int is_mapping = PyObject_IsInstance(obj, DcastMappingABC);
        if (is_mapping < 0) {
            return NULL;
        }
        if (is_mapping) {
            return NULL;
        }
    }

    PyObject *iter = PyObject_GetIter(obj);
    if (iter == NULL && PyErr_ExceptionMatches(PyExc_TypeError)) {
        PyErr_Clear();
    }
    return iter;
}

PyObject *
dcast_cast_spec(PyObject *obj, const DcastSpec *spec,
                    DcastRules rules, DcastError *err)
{
    if (Py_EnterRecursiveCall(" while casting obj")) {
        return NULL;
    }

    PyObject *result = NULL;
    switch (spec->kind) {
        case SPEC_ANY:
            Py_INCREF(obj);
            result = obj;
            break;
        case SPEC_NONE:
            if (obj == Py_None) {
                Py_INCREF(Py_None);
                result = Py_None;
            } else {
                dcast_err_set_type(err, "None", obj);
            }
            break;
        case SPEC_BOOL:
            result = dcast_cast_bool(obj, rules, err);
            break;
        case SPEC_INT:
            result = dcast_cast_int(obj, rules, err);
            break;
        case SPEC_FLOAT:
            result = dcast_cast_float(obj, rules, err);
            break;
        case SPEC_STR:
            result = dcast_cast_str(obj, rules, err);
            break;
        case SPEC_BYTES:
            result = dcast_cast_bytes(obj, rules, err);
            break;
        case SPEC_BYTEARRAY:
            result = dcast_cast_bytearray(obj, rules, err);
            break;
        case SPEC_COMPLEX:
            result = dcast_cast_complex(obj, rules, err);
            break;
        case SPEC_LIST:
            result = dcast_cast_list(obj, spec, rules, err);
            break;
        case SPEC_TUPLE_VAR:
            result = dcast_cast_tuple_var(obj, spec, rules, err);
            break;
        case SPEC_TUPLE_FIXED:
            result = dcast_cast_tuple_fixed(obj, spec, rules, err);
            break;
        case SPEC_SET:
            result = dcast_cast_set_like(obj, spec->data.set.item, 0, rules, err);
            break;
        case SPEC_FROZENSET:
            result = dcast_cast_set_like(obj, spec->data.frozenset.item, 1, rules, err);
            break;
        case SPEC_DICT:
            result = dcast_cast_dict(obj, spec, rules, err);
            break;
        case SPEC_UNION:
            result = dcast_cast_union(obj, spec, rules, err);
            break;
        case SPEC_DATACLASS:
            result = dcast_cast_dataclass(obj, spec, rules, err);
            break;
        case SPEC_LITERAL:
            result = dcast_cast_literal(obj, spec, err);
            break;
        case SPEC_ENUM:
            result = dcast_cast_enum(obj, spec, rules, err);
            break;
        case SPEC_TYPEDDICT:
            result = dcast_cast_typeddict(obj, spec, rules, err);
            break;
        case SPEC_NAMEDTUPLE:
            result = dcast_cast_namedtuple(obj, spec, rules, err);
            break;
        case SPEC_DECIMAL:
            result = dcast_cast_decimal(obj, spec, rules, err);
            break;
        case SPEC_UUID:
            result = dcast_cast_uuid(obj, spec, rules, err);
            break;
        case SPEC_PATH:
            result = dcast_cast_path(obj, spec, rules, err);
            break;
        case SPEC_DATETIME:
            result = dcast_cast_datetime(obj, spec, rules, err);
            break;
        case SPEC_DATE:
            result = dcast_cast_date(obj, spec, rules, err);
            break;
        case SPEC_TIME:
            result = dcast_cast_time(obj, spec, rules, err);
            break;
        case SPEC_TIMEDELTA:
            result = dcast_cast_timedelta(obj, spec, rules, err);
            break;
        case SPEC_CONSTRAINED: {
            PyObject *val = dcast_cast_spec(obj, spec->data.constrained.inner, rules, err);
            if (val != NULL) {
                int ok = dcast_check_constraints(val, spec, err);
                if (ok == 1) {
                    result = val;
                } else {
                    Py_DECREF(val);
                    result = NULL;
                }
            }
            break;
        }
    }

    Py_LeaveRecursiveCall();
    return result;
}

PyObject *
dcast_cast_with_default(PyObject *obj, const DcastSpec *spec,
                        DcastRules rules, PyObject *default_val)
{
    if (default_val != NULL && default_val != Py_None) {
        int ok = dcast_validate_spec(default_val, spec, DCAST_RULES_NONE);
        if (ok < 0) {
            return NULL;
        }
        if (!ok) {
            PyObject *type_name = PyObject_GetAttrString(
                (PyObject *)Py_TYPE(default_val), "__name__");
            if (type_name != NULL) {
                PyErr_Format(
                    PyExc_TypeError,
                    "default must be None or match typ strictly, got %S",
                    type_name);
                Py_DECREF(type_name);
            } else {
                PyErr_Clear();
                PyErr_SetString(
                    PyExc_TypeError,
                    "default must be None or match typ strictly");
            }
            return NULL;
        }
    }

    if (default_val != NULL) {
        PyObject *result = dcast_cast_spec(obj, spec, rules, NULL);
        if (result == NULL && !PyErr_Occurred()) {
            Py_INCREF(default_val);
            return default_val;
        }
        return result;
    }

    DcastError err;
    dcast_err_init(&err);
    PyObject *result = dcast_cast_spec(obj, spec, rules, &err);
    if (result == NULL) {
        if (!PyErr_Occurred()) {
            dcast_err_raise(&err);
        }
        dcast_err_clear(&err);
    }
    return result;
}

PyObject *
dcast_py_cast(PyObject *self, PyObject *args, PyObject *kwargs)
{
    (void)self;
    static char *kwlist[] = {"obj", "typ", "rules", "default", NULL};
    PyObject *obj = NULL;
    PyObject *typ = NULL;
    PyObject *rules_obj = NULL;
    PyObject *default_val = NULL;

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OO|O$O:cast", kwlist,
            &obj, &typ, &rules_obj, &default_val)) {
        return NULL;
    }

    DcastRules rules = DCAST_RULES_BASIC;
    if (rules_obj != NULL) {
        if (dcast_parse_rules(rules_obj, &rules) < 0) {
            return NULL;
        }
    }

    DcastSpec *spec = dcast_resolve_spec(typ);
    if (spec == NULL) {
        return NULL;
    }

    PyObject *result = dcast_cast_with_default(obj, spec, rules, default_val);
    Py_DECREF(spec);
    return result;
}
