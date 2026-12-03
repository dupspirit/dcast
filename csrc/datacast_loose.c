#include "datacast_loose.h"

#include <math.h>
#include <string.h>

#include "datacast.h"

PyObject *
dcast_cast_bool_loose(PyObject *value)
{
    if (dcast_is_bool(value)) {
        Py_INCREF(value);
        return value;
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
        dcast_set_validation_error("bool", value);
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
    dcast_set_validation_error("bool", value);
    return NULL;
}

PyObject *
dcast_cast_int_loose(PyObject *value)
{
    if (PyLong_Check(value)) {
        if (dcast_is_bool(value)) {
            return PyLong_FromLong(value == Py_True ? 1 : 0);
        }
        Py_INCREF(value);
        return value;
    }
    if (PyFloat_Check(value)) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        if (isfinite(d) && trunc(d) == d) {
            return PyNumber_Long(value);
        }
        dcast_set_validation_error("int", value);
        return NULL;
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyNumber_Long(value);
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_set_validation_error("int", value);
            return NULL;
        }
        return NULL;
    }
    dcast_set_validation_error("int", value);
    return NULL;
}

PyObject *
dcast_cast_float_loose(PyObject *value)
{
    if (PyFloat_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (PyLong_Check(value) && !dcast_is_bool(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted != NULL) {
            return converted;
        }
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            dcast_set_validation_error("float", value);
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
            dcast_set_validation_error("float", value);
            return NULL;
        }
        return NULL;
    }
    dcast_set_validation_error("float", value);
    return NULL;
}

PyObject *
dcast_cast_str_loose(PyObject *value)
{
    if (PyUnicode_Check(value)) {
        Py_INCREF(value);
        return value;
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
            dcast_set_validation_error("str", value);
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
            dcast_set_validation_error("str", value);
            return NULL;
        }
        return NULL;
    }
    dcast_set_validation_error("str", value);
    return NULL;
}

PyObject *
dcast_cast_bytes_loose(PyObject *value)
{
    if (PyBytes_Check(value)) {
        Py_INCREF(value);
        return value;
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
            dcast_set_validation_error("bytes", value);
            return NULL;
        }
        return NULL;
    }
    dcast_set_validation_error("bytes", value);
    return NULL;
}

PyObject *
dcast_cast_bytearray_loose(PyObject *value)
{
    if (PyByteArray_Check(value)) {
        Py_INCREF(value);
        return value;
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
                dcast_set_validation_error("bytearray", value);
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
    dcast_set_validation_error("bytearray", value);
    return NULL;
}

PyObject *
dcast_cast_complex_loose(PyObject *value)
{
    if (PyComplex_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (PyFloat_Check(value)) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        return PyComplex_FromDoubles(d, 0.0);
    }
    if (PyLong_Check(value) && !dcast_is_bool(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted == NULL) {
            if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
                PyErr_Clear();
                dcast_set_validation_error("complex", value);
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
            dcast_set_validation_error("complex", value);
            return NULL;
        }
        return NULL;
    }
    dcast_set_validation_error("complex", value);
    return NULL;
}

PyObject *
dcast_cast_list_loose(PyObject *value, const DcastSpec *spec)
{
    int is_list = PyList_Check(value);
    int is_tuple = !is_list && PyTuple_Check(value);
    if (!is_list && !is_tuple) {
        dcast_set_validation_error("list", value);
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
        PyObject *casted = dcast_datacast_loose(item, item_spec);
        if (casted == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        /* PyList_SetItem steals reference to casted. */
        PyList_SetItem(out, i, casted);
    }
    return out;
}

PyObject *
dcast_cast_tuple_var_loose(PyObject *value, const DcastSpec *spec)
{
    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && PyList_Check(value);
    if (!is_tuple && !is_list) {
        dcast_set_validation_error("tuple", value);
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
        PyObject *casted = dcast_datacast_loose(item, item_spec);
        if (casted == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        /* PyTuple_SetItem steals reference to casted. */
        PyTuple_SetItem(out, i, casted);
    }
    return out;
}

PyObject *
dcast_cast_tuple_fixed_loose(PyObject *value, const DcastSpec *spec)
{
    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && PyList_Check(value);
    if (!is_tuple && !is_list) {
        dcast_set_validation_error("tuple", value);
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
        PyObject *casted = dcast_datacast_loose(item, items[i]);
        if (casted == NULL) {
            Py_DECREF(out);
            return NULL;
        }
        /* PyTuple_SetItem steals reference to casted. */
        PyTuple_SetItem(out, i, casted);
    }
    return out;
}

PyObject *
dcast_cast_set_like_loose(PyObject *value, const DcastSpec *item_spec, int is_frozen)
{
    const char *expected = is_frozen ? "frozenset" : "set";
    if (!PyAnySet_Check(value) && !PyList_Check(value) && !PyTuple_Check(value)) {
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
        PyObject *casted = dcast_datacast_loose(item, item_spec);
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

PyObject *
dcast_cast_union_loose(PyObject *value, const DcastSpec *spec)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;

    /* Pass 1: try strict match first so e.g. datacast(42, str | int, strict=False) -> 42. */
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

    /* Pass 2: try non-strict coercion in declared order. */
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *res = dcast_datacast_loose(value, items[i]);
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

PyObject *
dcast_cast_dataclass_loose(PyObject *value, const DcastSpec *spec)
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
            PyObject *casted = dcast_datacast_loose(attr, fields[i].spec);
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
            PyObject *casted = dcast_datacast_loose(item, fields[i].spec);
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
            PyObject *casted = dcast_datacast_loose(item, fields[i].spec);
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

    if (PyList_Check(value) || PyTuple_Check(value)) {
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
                PyObject *casted = dcast_datacast_loose(item, fields[i].spec);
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
        PyObject *res = dcast_call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    dcast_set_validation_error("dataclass", value);
    return NULL;
}
