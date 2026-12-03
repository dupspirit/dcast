#include "datacast.h"

#include <math.h>
#include <string.h>

static inline int
is_bool_obj(PyObject *obj)
{
    return obj == Py_True || obj == Py_False;
}

static void
set_validation_error(const char *expected, PyObject *value)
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

static PyObject *
cast_bool(PyObject *value, int strict)
{
    if (is_bool_obj(value)) {
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("bool", value);
        return NULL;
    }
    if (PyLong_Check(value)) {
        int overflow = 0;
        long v = PyLong_AsLongAndOverflow(value, &overflow);
        if (v == -1 && PyErr_Occurred()) {
            return NULL;
        }
        if (!overflow && (v == 0 || v == 1)) {
            return PyBool_FromLong(v);
        }
        set_validation_error("bool", value);
        return NULL;
    }
    if (PyUnicode_Check(value)) {
        Py_ssize_t len = 0;
        const char *s = PyUnicode_AsUTF8AndSize(value, &len);
        if (s == NULL) {
            return NULL;
        }
        while (len > 0 && (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')) {
            s++;
            len--;
        }
        while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
                           s[len - 1] == '\n' || s[len - 1] == '\r')) {
            len--;
        }
        if ((len == 1 && s[0] == '1') ||
            (len == 4 &&
             (s[0] == 't' || s[0] == 'T') &&
             (s[1] == 'r' || s[1] == 'R') &&
             (s[2] == 'u' || s[2] == 'U') &&
             (s[3] == 'e' || s[3] == 'E'))) {
            Py_RETURN_TRUE;
        }
        if ((len == 1 && s[0] == '0') ||
            (len == 5 &&
             (s[0] == 'f' || s[0] == 'F') &&
             (s[1] == 'a' || s[1] == 'A') &&
             (s[2] == 'l' || s[2] == 'L') &&
             (s[3] == 's' || s[3] == 'S') &&
             (s[4] == 'e' || s[4] == 'E'))) {
            Py_RETURN_FALSE;
        }
    }
    set_validation_error("bool", value);
    return NULL;
}

static PyObject *
cast_int(PyObject *value, int strict)
{
    if (PyLong_Check(value)) {
        if (is_bool_obj(value)) {
            if (strict) {
                set_validation_error("int", value);
                return NULL;
            }
            return PyLong_FromLong(value == Py_True ? 1 : 0);
        }
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("int", value);
        return NULL;
    }
    if (PyFloat_Check(value)) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        if (isfinite(d) && trunc(d) == d) {
            return PyNumber_Long(value);
        }
        set_validation_error("int", value);
        return NULL;
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyNumber_Long(value);
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            set_validation_error("int", value);
            return NULL;
        }
        return NULL;
    }
    set_validation_error("int", value);
    return NULL;
}

static PyObject *
cast_float(PyObject *value, int strict)
{
    if (PyFloat_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("float", value);
        return NULL;
    }
    if (PyLong_Check(value) && !is_bool_obj(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted != NULL) {
            return converted;
        }
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            set_validation_error("float", value);
            return NULL;
        }
        return NULL;
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyFloat_FromString(value);
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            set_validation_error("float", value);
            return NULL;
        }
        return NULL;
    }
    set_validation_error("float", value);
    return NULL;
}

static PyObject *
cast_str(PyObject *value, int strict)
{
    if (PyUnicode_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("str", value);
        return NULL;
    }
    if (PyLong_Check(value) || PyFloat_Check(value)) {
        return PyObject_Str(value);
    }
    if (PyBytes_Check(value)) {
        char *buf = NULL;
        Py_ssize_t len = 0;
        if (PyBytes_AsStringAndSize(value, &buf, &len) < 0) {
            return NULL;
        }
        PyObject *decoded = PyUnicode_DecodeUTF8(buf, len, "strict");
        if (decoded != NULL) {
            return decoded;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeDecodeError)) {
            PyErr_Clear();
            set_validation_error("str", value);
            return NULL;
        }
        return NULL;
    }
    if (PyByteArray_Check(value)) {
        const char *buf = PyByteArray_AsString(value);
        Py_ssize_t len = PyByteArray_Size(value);
        PyObject *decoded = PyUnicode_DecodeUTF8(buf, len, "strict");
        if (decoded != NULL) {
            return decoded;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeDecodeError)) {
            PyErr_Clear();
            set_validation_error("str", value);
            return NULL;
        }
        return NULL;
    }
    set_validation_error("str", value);
    return NULL;
}

static PyObject *
cast_bytes(PyObject *value, int strict)
{
    if (PyBytes_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("bytes", value);
        return NULL;
    }
    if (PyByteArray_Check(value)) {
        const char *buf = PyByteArray_AsString(value);
        Py_ssize_t len = PyByteArray_Size(value);
        return PyBytes_FromStringAndSize(buf, len);
    }
    if (PyUnicode_Check(value)) {
        PyObject *encoded = PyUnicode_AsUTF8String(value);
        if (encoded != NULL) {
            return encoded;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) {
            PyErr_Clear();
            set_validation_error("bytes", value);
            return NULL;
        }
        return NULL;
    }
    set_validation_error("bytes", value);
    return NULL;
}

static PyObject *
cast_bytearray(PyObject *value, int strict)
{
    if (PyByteArray_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("bytearray", value);
        return NULL;
    }
    if (PyBytes_Check(value)) {
        char *buf = NULL;
        Py_ssize_t len = 0;
        if (PyBytes_AsStringAndSize(value, &buf, &len) < 0) {
            return NULL;
        }
        return PyByteArray_FromStringAndSize(buf, len);
    }
    if (PyUnicode_Check(value)) {
        PyObject *encoded = PyUnicode_AsUTF8String(value);
        if (encoded == NULL) {
            if (PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) {
                PyErr_Clear();
                set_validation_error("bytearray", value);
            }
            return NULL;
        }
        char *buf = NULL;
        Py_ssize_t len = 0;
        if (PyBytes_AsStringAndSize(encoded, &buf, &len) < 0) {
            Py_DECREF(encoded);
            return NULL;
        }
        PyObject *res = PyByteArray_FromStringAndSize(buf, len);
        Py_DECREF(encoded);
        return res;
    }
    set_validation_error("bytearray", value);
    return NULL;
}

static PyObject *
cast_complex(PyObject *value, int strict)
{
    if (PyComplex_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (strict) {
        set_validation_error("complex", value);
        return NULL;
    }
    if (PyFloat_Check(value)) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        return PyComplex_FromDoubles(d, 0.0);
    }
    if (PyLong_Check(value) && !is_bool_obj(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted == NULL) {
            if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
                PyErr_Clear();
                set_validation_error("complex", value);
            }
            return NULL;
        }
        double d = PyFloat_AsDouble(converted);
        Py_DECREF(converted);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        return PyComplex_FromDoubles(d, 0.0);
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyObject_CallFunctionObjArgs(
            (PyObject *)&PyComplex_Type, value, NULL
        );
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            set_validation_error("complex", value);
            return NULL;
        }
        return NULL;
    }
    set_validation_error("complex", value);
    return NULL;
}

static PyObject *
cast_list(PyObject *value, const DcastSpec *spec, int strict)
{
    int is_list = PyList_Check(value);
    int is_tuple = !is_list && !strict && PyTuple_Check(value);
    if (!is_list && !is_tuple) {
        set_validation_error("list", value);
        return NULL;
    }

    Py_ssize_t n = is_list ? PyList_Size(value) : PyTuple_Size(value);
    PyObject *out = PyList_New(n);
    if (out == NULL) {
        return NULL;
    }

    const DcastSpec *item_spec = spec->data.list.item;
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject *item = is_list ? PyList_GetItem(value, i) : PyTuple_GetItem(value, i);
        if (item == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *casted = dcast_datacast_spec(item, item_spec, strict);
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
cast_tuple_var(PyObject *value, const DcastSpec *spec, int strict)
{
    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && !strict && PyList_Check(value);
    if (!is_tuple && !is_list) {
        set_validation_error("tuple", value);
        return NULL;
    }

    Py_ssize_t n = is_tuple ? PyTuple_Size(value) : PyList_Size(value);
    PyObject *out = PyTuple_New(n);
    if (out == NULL) {
        return NULL;
    }

    const DcastSpec *item_spec = spec->data.tuple_var.item;
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject *item = is_tuple ? PyTuple_GetItem(value, i)
                                  : PyList_GetItem(value, i);
        if (item == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *casted = dcast_datacast_spec(item, item_spec, strict);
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
cast_tuple_fixed(PyObject *value, const DcastSpec *spec, int strict)
{
    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && !strict && PyList_Check(value);
    if (!is_tuple && !is_list) {
        set_validation_error("tuple", value);
        return NULL;
    }

    Py_ssize_t count = spec->data.tuple_fixed.count;
    Py_ssize_t n = is_tuple ? PyTuple_Size(value) : PyList_Size(value);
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
        PyObject *item = is_tuple ? PyTuple_GetItem(value, i)
                                  : PyList_GetItem(value, i);
        if (item == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        PyObject *casted = dcast_datacast_spec(item, items[i], strict);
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
cast_set_like(PyObject *value, const DcastSpec *item_spec, int is_frozen, int strict)
{
    const char *expected = is_frozen ? "frozenset" : "set";
    int exact = is_frozen ? PyFrozenSet_Check(value) : PySet_Check(value);
    if (!exact) {
        if (strict || (!PyAnySet_Check(value) && !PyList_Check(value) && !PyTuple_Check(value))) {
            set_validation_error(expected, value);
            return NULL;
        }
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
        PyObject *casted = dcast_datacast_spec(item, item_spec, strict);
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
                set_validation_error("hashable item", casted);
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
        set_validation_error("dict", value);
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
cast_union(PyObject *value, const DcastSpec *spec, int strict)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;

    /* Pass 1: try strict match first so e.g. datacast(42, str | int, strict=False) -> 42. */
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *res = dcast_datacast_spec(value, items[i], 1);
        if (res != NULL) {
            return res;
        }
        if (!PyErr_ExceptionMatches(DcastValidationError)) {
            return NULL;
        }
        PyErr_Clear();
    }

    if (!strict) {
        /* Pass 2: try non-strict coercion in declared order. */
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *res = dcast_datacast_spec(value, items[i], 0);
            if (res != NULL) {
                return res;
            }
            if (!PyErr_ExceptionMatches(DcastValidationError)) {
                return NULL;
            }
            PyErr_Clear();
        }
    }

    set_validation_error("union member", value);
    return NULL;
}

static PyObject *
call_dataclass(PyObject *cls, PyObject *kwargs)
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
cast_dataclass(PyObject *value, const DcastSpec *spec, int strict)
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
            PyObject *casted = dcast_datacast_spec(attr, fields[i].spec, strict);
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
        PyObject *res = call_dataclass(cls, kwargs);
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
            PyObject *casted = dcast_datacast_spec(item, fields[i].spec, strict);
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
        PyObject *res = call_dataclass(cls, kwargs);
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
            PyObject *casted = dcast_datacast_spec(item, fields[i].spec, strict);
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
        PyObject *res = call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    if (!strict && (PyList_Check(value) || PyTuple_Check(value))) {
        int is_list = PyList_Check(value);
        Py_ssize_t seq_len = is_list ? PyList_Size(value) : PyTuple_Size(value);
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            return NULL;
        }
        Py_ssize_t pos_idx = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            if (fields[i].kw_only) {
                if (!fields[i].has_default) {
                    Py_DECREF(kwargs);
                    PyErr_Format(DcastValidationError,
                                 "Missing required keyword-only field %R", fields[i].name);
                    return NULL;
                }
                continue;
            }
            if (pos_idx < seq_len) {
                PyObject *item = is_list ? PyList_GetItem(value, pos_idx)
                                         : PyTuple_GetItem(value, pos_idx);
                if (item == NULL) {
                    Py_DECREF(kwargs);
                    return NULL;
                }
                PyObject *casted = dcast_datacast_spec(item, fields[i].spec, strict);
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
                pos_idx++;
            } else if (!fields[i].has_default) {
                Py_DECREF(kwargs);
                PyErr_Format(DcastValidationError,
                             "Missing required field %R", fields[i].name);
                return NULL;
            }
        }
        if (pos_idx < seq_len) {
            Py_DECREF(kwargs);
            PyErr_Format(DcastValidationError,
                         "Too many positional items: got %zd, expected at most %zd",
                         seq_len, pos_idx);
            return NULL;
        }
        PyObject *res = call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    set_validation_error("dataclass", value);
    return NULL;
}

PyObject *
dcast_datacast_spec(PyObject *value, const DcastSpec *spec, int strict)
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
                set_validation_error("None", value);
            }
            break;
        case SPEC_BOOL:
            result = cast_bool(value, strict);
            break;
        case SPEC_INT:
            result = cast_int(value, strict);
            break;
        case SPEC_FLOAT:
            result = cast_float(value, strict);
            break;
        case SPEC_STR:
            result = cast_str(value, strict);
            break;
        case SPEC_BYTES:
            result = cast_bytes(value, strict);
            break;
        case SPEC_BYTEARRAY:
            result = cast_bytearray(value, strict);
            break;
        case SPEC_COMPLEX:
            result = cast_complex(value, strict);
            break;
        case SPEC_LIST:
            result = cast_list(value, spec, strict);
            break;
        case SPEC_TUPLE_VAR:
            result = cast_tuple_var(value, spec, strict);
            break;
        case SPEC_TUPLE_FIXED:
            result = cast_tuple_fixed(value, spec, strict);
            break;
        case SPEC_SET:
            result = cast_set_like(value, spec->data.set.item, 0, strict);
            break;
        case SPEC_FROZENSET:
            result = cast_set_like(value, spec->data.frozenset.item, 1, strict);
            break;
        case SPEC_DICT:
            result = cast_dict(value, spec, strict);
            break;
        case SPEC_UNION:
            result = cast_union(value, spec, strict);
            break;
        case SPEC_DATACLASS:
            result = cast_dataclass(value, spec, strict);
            break;
    }

    Py_LeaveRecursiveCall();
    return result;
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
            args, kwargs, "OO|p$O:datacast", kwlist,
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
