#include "datacast.h"

#include "datacast_loose.h"

void
dcast_set_validation_error(const char *expected, PyObject *value)
{
    PyTypeObject *tp = Py_TYPE(value);
    PyObject *type_name = PyObject_GetAttrString((PyObject *)tp, "__name__");
    if (type_name != NULL) {
        PyErr_Format(DcastValidationError, "Expected %s, got %S", expected, type_name);
        Py_DECREF(type_name);
    } else {
        PyErr_Clear();
        PyErr_Format(DcastValidationError, "Expected %s", expected);
    }
}

PyObject *
dcast_call_dataclass(PyObject *cls, PyObject *kwargs)
{
    PyObject *empty_args = PyTuple_New(0);
    if (empty_args == NULL) {
        return NULL;
    }
    PyObject *instance = PyObject_Call(cls, empty_args, kwargs);
    Py_DECREF(empty_args);
    return instance;
}

static PyObject *
cast_bool_strict(PyObject *value)
{
    if (dcast_is_bool(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("bool", value);
    return NULL;
}

static PyObject *
cast_int_strict(PyObject *value)
{
    if (PyLong_Check(value) && !dcast_is_bool(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("int", value);
    return NULL;
}

static PyObject *
cast_float_strict(PyObject *value)
{
    if (PyFloat_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("float", value);
    return NULL;
}

static PyObject *
cast_str_strict(PyObject *value)
{
    if (PyUnicode_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("str", value);
    return NULL;
}

static PyObject *
cast_bytes_strict(PyObject *value)
{
    if (PyBytes_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("bytes", value);
    return NULL;
}

static PyObject *
cast_bytearray_strict(PyObject *value)
{
    if (PyByteArray_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("bytearray", value);
    return NULL;
}

static PyObject *
cast_complex_strict(PyObject *value)
{
    if (PyComplex_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    dcast_set_validation_error("complex", value);
    return NULL;
}

static PyObject *
cast_list_strict(PyObject *value, const DcastSpec *spec)
{
    if (!PyList_Check(value)) {
        dcast_set_validation_error("list", value);
        return NULL;
    }

    Py_ssize_t n = PyList_Size(value);
    PyObject *out = PyList_New(n);
    if (out == NULL) {
        return NULL;
    }

    const DcastSpec *item_spec = spec->data.list.item;
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject *item = PyList_GetItem(value, i);
        if (item == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *casted = dcast_datacast_strict(item, item_spec);
        if (casted == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        /* PyList_SetItem steals reference to casted. */
        PyList_SetItem(out, i, casted);
    }
    return out;
}

static PyObject *
cast_tuple_var_strict(PyObject *value, const DcastSpec *spec)
{
    if (!PyTuple_Check(value)) {
        dcast_set_validation_error("tuple", value);
        return NULL;
    }

    Py_ssize_t n = PyTuple_Size(value);
    PyObject *out = PyTuple_New(n);
    if (out == NULL) {
        return NULL;
    }

    const DcastSpec *item_spec = spec->data.tuple_var.item;
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject *item = PyTuple_GetItem(value, i);
        if (item == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *casted = dcast_datacast_strict(item, item_spec);
        if (casted == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        /* PyTuple_SetItem steals reference to casted. */
        PyTuple_SetItem(out, i, casted);
    }
    return out;
}

static PyObject *
cast_tuple_fixed_strict(PyObject *value, const DcastSpec *spec)
{
    if (!PyTuple_Check(value)) {
        dcast_set_validation_error("tuple", value);
        return NULL;
    }

    Py_ssize_t count = spec->data.tuple_fixed.count;
    Py_ssize_t n = PyTuple_Size(value);
    if (n != count) {
        PyErr_Format(DcastValidationError,
                     "Expected tuple of length %zd, got length %zd", count, n);
        return NULL;
    }

    PyObject *out = PyTuple_New(count);
    if (out == NULL) {
        return NULL;
    }

    DcastSpec **items = spec->data.tuple_fixed.items;
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = PyTuple_GetItem(value, i);
        if (item == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *casted = dcast_datacast_strict(item, items[i]);
        if (casted == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        /* PyTuple_SetItem steals reference to casted. */
        PyTuple_SetItem(out, i, casted);
    }
    return out;
}

static PyObject *
cast_set_like_strict(PyObject *value, const DcastSpec *item_spec, int is_frozen)
{
    const char *expected = is_frozen ? "frozenset" : "set";
    int exact = is_frozen ? PyFrozenSet_Check(value) : PySet_Check(value);
    if (!exact) {
        dcast_set_validation_error(expected, value);
        return NULL;
    }

    PyObject *tmp = PySet_New(NULL);
    if (tmp == NULL) {
        return NULL;
    }

    PyObject *iter = PyObject_GetIter(value);
    if (iter == NULL) {
        Py_DECREF(tmp);
        return NULL;
    }

    PyObject *item = NULL;
    while ((item = PyIter_Next(iter)) != NULL) {
        PyObject *casted = dcast_datacast_strict(item, item_spec);
        Py_DECREF(item);
        if (casted == NULL) {
            Py_DECREF(iter);
            Py_DECREF(tmp);
            return NULL;
        }
        if (PySet_Add(tmp, casted) < 0) {
            int is_unhashable = PyErr_ExceptionMatches(PyExc_TypeError);
            Py_DECREF(iter);
            Py_DECREF(tmp);
            if (is_unhashable) {
                PyErr_Clear();
                dcast_set_validation_error("hashable item", casted);
            }
            Py_DECREF(casted);
            return NULL;
        }
        Py_DECREF(casted);
    }
    Py_DECREF(iter);
    if (PyErr_Occurred()) {
        Py_DECREF(tmp);
        return NULL;
    }

    if (is_frozen) {
        PyObject *frozen = PyFrozenSet_New(tmp);
        Py_DECREF(tmp);
        return frozen;
    }
    return tmp;
}

static PyObject *
cast_dict(PyObject *value, const DcastSpec *spec, int strict)
{
    if (!PyDict_Check(value)) {
        dcast_set_validation_error("dict", value);
        return NULL;
    }

    PyObject *out = PyDict_New();
    if (out == NULL) {
        return NULL;
    }

    const DcastSpec *key_spec = spec->data.dict.key;
    const DcastSpec *val_spec = spec->data.dict.value;
    PyObject *k = NULL;
    PyObject *v = NULL;
    Py_ssize_t pos = 0;
    while (PyDict_Next(value, &pos, &k, &v)) {
        PyObject *cast_k = dcast_datacast_spec(k, key_spec, strict);
        if (cast_k == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *cast_v = dcast_datacast_spec(v, val_spec, strict);
        if (cast_v == NULL) {
            Py_DECREF(cast_k);
            Py_DECREF(out);
            return NULL;
        }
        if (PyDict_SetItem(out, cast_k, cast_v) < 0) {
            Py_DECREF(cast_k);
            Py_DECREF(cast_v);
            Py_DECREF(out);
            return NULL;
        }
        Py_DECREF(cast_k);
        Py_DECREF(cast_v);
    }
    return out;
}

static PyObject *
cast_union_strict(PyObject *value, const DcastSpec *spec)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;

    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *res = dcast_datacast_strict(value, items[i]);
        if (res != NULL) {
            return res;
        }
        if (!PyErr_ExceptionMatches(DcastValidationError)) {
            return NULL;
        }
        PyErr_Clear();
    }

    dcast_set_validation_error("union member", value);
    return NULL;
}

static PyObject *
cast_dataclass_strict(PyObject *value, const DcastSpec *spec)
{
    PyObject *cls = spec->data.dataclass.cls;
    const DcastField *fields = spec->data.dataclass.fields;
    Py_ssize_t count = spec->data.dataclass.count;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            return NULL;
        }
        int changed = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *attr = PyObject_GetAttr(value, fields[i].name);
            if (attr == NULL) {
                Py_DECREF(kwargs);
                if (PyErr_ExceptionMatches(PyExc_AttributeError)) {
                    PyErr_Clear();
                    PyErr_Format(DcastValidationError,
                                 "Missing field %R", fields[i].name);
                }
                return NULL;
            }
            PyObject *casted = dcast_datacast_strict(attr, fields[i].spec);
            if (casted == NULL) {
                Py_DECREF(attr);
                Py_DECREF(kwargs);
                return NULL;
            }
            if (casted != attr) {
                changed = 1;
            }
            Py_DECREF(attr);
            if (PyDict_SetItem(kwargs, fields[i].name, casted) < 0) {
                Py_DECREF(casted);
                Py_DECREF(kwargs);
                return NULL;
            }
            Py_DECREF(casted);
        }
        if (!changed) {
            Py_DECREF(kwargs);
            Py_INCREF(value);
            return value;
        }
        PyObject *res = dcast_call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    if (PyDict_Check(value)) {
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            return NULL;
        }
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = PyDict_GetItemWithError(value, fields[i].name);
            if (item == NULL) {
                if (PyErr_Occurred()) {
                    Py_DECREF(kwargs);
                    return NULL;
                }
                if (!fields[i].has_default) {
                    Py_DECREF(kwargs);
                    PyErr_Format(DcastValidationError,
                                 "Missing required field %R", fields[i].name);
                    return NULL;
                }
                continue;
            }
            PyObject *casted = dcast_datacast_strict(item, fields[i].spec);
            if (casted == NULL) {
                Py_DECREF(kwargs);
                return NULL;
            }
            if (PyDict_SetItem(kwargs, fields[i].name, casted) < 0) {
                Py_DECREF(casted);
                Py_DECREF(kwargs);
                return NULL;
            }
            Py_DECREF(casted);
        }
        PyObject *res = dcast_call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    int is_mapping = PyObject_IsInstance(value, DcastMappingABC);
    if (is_mapping < 0) {
        return NULL;
    }
    if (is_mapping) {
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            return NULL;
        }
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = PyObject_GetItem(value, fields[i].name);
            if (item == NULL) {
                if (PyErr_ExceptionMatches(PyExc_KeyError)) {
                    PyErr_Clear();
                    if (!fields[i].has_default) {
                        Py_DECREF(kwargs);
                        PyErr_Format(DcastValidationError,
                                     "Missing required field %R", fields[i].name);
                        return NULL;
                    }
                    continue;
                }
                Py_DECREF(kwargs);
                return NULL;
            }
            PyObject *casted = dcast_datacast_strict(item, fields[i].spec);
            Py_DECREF(item);
            if (casted == NULL) {
                Py_DECREF(kwargs);
                return NULL;
            }
            if (PyDict_SetItem(kwargs, fields[i].name, casted) < 0) {
                Py_DECREF(casted);
                Py_DECREF(kwargs);
                return NULL;
            }
            Py_DECREF(casted);
        }
        PyObject *res = dcast_call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    dcast_set_validation_error("dataclass", value);
    return NULL;
}

PyObject *
dcast_datacast_strict(PyObject *value, const DcastSpec *spec)
{
    if (Py_EnterRecursiveCall(" while casting value")) {
        return NULL;
    }

    PyObject *result = NULL;
    switch (spec->kind) {
        case SPEC_ANY:
            Py_INCREF(value);
            result = value;
            break;
        case SPEC_NONE:
            if (value == Py_None) {
                Py_INCREF(Py_None);
                result = Py_None;
            } else {
                dcast_set_validation_error("None", value);
            }
            break;
        case SPEC_BOOL:
            result = cast_bool_strict(value);
            break;
        case SPEC_INT:
            result = cast_int_strict(value);
            break;
        case SPEC_FLOAT:
            result = cast_float_strict(value);
            break;
        case SPEC_STR:
            result = cast_str_strict(value);
            break;
        case SPEC_BYTES:
            result = cast_bytes_strict(value);
            break;
        case SPEC_BYTEARRAY:
            result = cast_bytearray_strict(value);
            break;
        case SPEC_COMPLEX:
            result = cast_complex_strict(value);
            break;
        case SPEC_LIST:
            result = cast_list_strict(value, spec);
            break;
        case SPEC_TUPLE_VAR:
            result = cast_tuple_var_strict(value, spec);
            break;
        case SPEC_TUPLE_FIXED:
            result = cast_tuple_fixed_strict(value, spec);
            break;
        case SPEC_SET:
            result = cast_set_like_strict(value, spec->data.set.item, 0);
            break;
        case SPEC_FROZENSET:
            result = cast_set_like_strict(value, spec->data.frozenset.item, 1);
            break;
        case SPEC_DICT:
            result = cast_dict(value, spec, 1);
            break;
        case SPEC_UNION:
            result = cast_union_strict(value, spec);
            break;
        case SPEC_DATACLASS:
            result = cast_dataclass_strict(value, spec);
            break;
    }

    Py_LeaveRecursiveCall();
    return result;
}

PyObject *
dcast_datacast_loose(PyObject *value, const DcastSpec *spec)
{
    if (Py_EnterRecursiveCall(" while casting value")) {
        return NULL;
    }

    PyObject *result = NULL;
    switch (spec->kind) {
        case SPEC_ANY:
            Py_INCREF(value);
            result = value;
            break;
        case SPEC_NONE:
            if (value == Py_None) {
                Py_INCREF(Py_None);
                result = Py_None;
            } else {
                dcast_set_validation_error("None", value);
            }
            break;
        case SPEC_BOOL:
            result = dcast_cast_bool_loose(value);
            break;
        case SPEC_INT:
            result = dcast_cast_int_loose(value);
            break;
        case SPEC_FLOAT:
            result = dcast_cast_float_loose(value);
            break;
        case SPEC_STR:
            result = dcast_cast_str_loose(value);
            break;
        case SPEC_BYTES:
            result = dcast_cast_bytes_loose(value);
            break;
        case SPEC_BYTEARRAY:
            result = dcast_cast_bytearray_loose(value);
            break;
        case SPEC_COMPLEX:
            result = dcast_cast_complex_loose(value);
            break;
        case SPEC_LIST:
            result = dcast_cast_list_loose(value, spec);
            break;
        case SPEC_TUPLE_VAR:
            result = dcast_cast_tuple_var_loose(value, spec);
            break;
        case SPEC_TUPLE_FIXED:
            result = dcast_cast_tuple_fixed_loose(value, spec);
            break;
        case SPEC_SET:
            result = dcast_cast_set_like_loose(value, spec->data.set.item, 0);
            break;
        case SPEC_FROZENSET:
            result = dcast_cast_set_like_loose(value, spec->data.frozenset.item, 1);
            break;
        case SPEC_DICT:
            result = cast_dict(value, spec, 0);
            break;
        case SPEC_UNION:
            result = dcast_cast_union_loose(value, spec);
            break;
        case SPEC_DATACLASS:
            result = dcast_cast_dataclass_loose(value, spec);
            break;
    }

    Py_LeaveRecursiveCall();
    return result;
}

PyObject *
dcast_datacast_spec(PyObject *value, const DcastSpec *spec, int strict)
{
    return strict ? dcast_datacast_strict(value, spec)
                  : dcast_datacast_loose(value, spec);
}

PyObject *
dcast_py_datacast(PyObject *self, PyObject *args, PyObject *kwargs)
{
    (void)self;
    static char *kwlist[] = {"value", "target", "strict", "default", NULL};
    PyObject *value = NULL;
    PyObject *target = NULL;
    int strict = 1;
    PyObject *default_val = NULL;

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OO|$pO:datacast", kwlist,
            &value, &target, &strict, &default_val)) {
        return NULL;
    }

    DcastSpec *spec = dcast_resolve_spec(target);
    if (spec == NULL) {
        return NULL;
    }

    PyObject *result = dcast_datacast_spec(value, spec, strict);
    Py_DECREF(spec);
    if (result == NULL && default_val != NULL &&
        PyErr_ExceptionMatches(DcastValidationError)) {
        PyErr_Clear();
        Py_INCREF(default_val);
        return default_val;
    }
    return result;
}
