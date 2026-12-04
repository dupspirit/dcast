#include "datacast.h"
#include "validate.h"

#include <math.h>
#include <string.h>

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

/*
 * Returns an iterator for generic iterables (excluding str, bytes, bytearray,
 * dict, and Mapping). Returns NULL with no exception set if excluded or not
 * iterable; returns NULL with an exception set on unexpected Python errors.
 */
static PyObject *
get_generic_iter(PyObject *value)
{
    if (PyUnicode_Check(value) || PyBytes_Check(value) ||
        PyByteArray_Check(value) || PyDict_Check(value)) {
        return NULL;
    }
    if (!PyList_Check(value) && !PyTuple_Check(value) && !PyAnySet_Check(value)) {
        int is_mapping = PyObject_IsInstance(value, DcastMappingABC);
        if (is_mapping < 0) {
            return NULL;
        }
        if (is_mapping) {
            return NULL;
        }
    }

    PyObject *iter = PyObject_GetIter(value);
    if (iter == NULL && PyErr_ExceptionMatches(PyExc_TypeError)) {
        PyErr_Clear();
    }
    return iter;
}

static PyObject *
cast_bool(PyObject *value, DcastRules rules, DcastError *err)
{
    if (dcast_is_bool(value)) {
        Py_INCREF(value);
        return value;
    }
    if ((rules & DCAST_R_BOOL_FROM_INT) && PyLong_Check(value)) {
        int overflow = 0;
        long v = PyLong_AsLongAndOverflow(value, &overflow);
        if (v == -1 && PyErr_Occurred()) {
            return NULL;
        }
        if (!overflow && (v == 0 || v == 1)) {
            return PyBool_FromLong(v);
        }
    }
    if ((rules & DCAST_R_BOOL_FROM_STR) && PyUnicode_Check(value)) {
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
    if (rules & DCAST_R_BOOL_FROM_ANY) {
        int truth = PyObject_IsTrue(value);
        if (truth < 0) {
            return NULL;
        }
        return PyBool_FromLong(truth);
    }
    dcast_err_set_type(err, "bool", value);
    return NULL;
}

static PyObject *
cast_int(PyObject *value, DcastRules rules, DcastError *err)
{
    if (PyLong_Check(value)) {
        if (!dcast_is_bool(value)) {
            Py_INCREF(value);
            return value;
        }
        if (rules & DCAST_R_INT_FROM_BOOL) {
            return PyLong_FromLong(value == Py_True ? 1 : 0);
        }
        dcast_err_set_type(err, "int", value);
        return NULL;
    }
    if (PyFloat_Check(value) &&
        (rules & (DCAST_R_INT_FROM_FLOAT_EXACT | DCAST_R_INT_FROM_FLOAT_TRUNC))) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        if (isfinite(d) &&
            ((rules & DCAST_R_INT_FROM_FLOAT_TRUNC) || trunc(d) == d)) {
            return PyNumber_Long(value);
        }
        dcast_err_set_type(err, "int", value);
        return NULL;
    }
    if ((rules & DCAST_R_INT_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *parsed = PyNumber_Long(value);
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_type(err, "int", value);
            return NULL;
        }
        return NULL;
    }
    dcast_err_set_type(err, "int", value);
    return NULL;
}

static PyObject *
cast_float(PyObject *value, DcastRules rules, DcastError *err)
{
    if (PyFloat_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (dcast_is_bool(value)) {
        if (rules & DCAST_R_FLOAT_FROM_BOOL) {
            return PyFloat_FromDouble(value == Py_True ? 1.0 : 0.0);
        }
        dcast_err_set_type(err, "float", value);
        return NULL;
    }
    if ((rules & DCAST_R_FLOAT_FROM_INT) && PyLong_Check(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted != NULL) {
            return converted;
        }
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            dcast_err_set_type(err, "float", value);
            return NULL;
        }
        return NULL;
    }
    if ((rules & DCAST_R_FLOAT_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *parsed = PyFloat_FromString(value);
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_type(err, "float", value);
            return NULL;
        }
        return NULL;
    }
    dcast_err_set_type(err, "float", value);
    return NULL;
}

static PyObject *
cast_complex(PyObject *value, DcastRules rules, DcastError *err)
{
    if (PyComplex_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if (dcast_is_bool(value)) {
        if (rules & DCAST_R_COMPLEX_FROM_BOOL) {
            return PyComplex_FromDoubles(value == Py_True ? 1.0 : 0.0, 0.0);
        }
        dcast_err_set_type(err, "complex", value);
        return NULL;
    }
    if (rules & DCAST_R_COMPLEX_FROM_NUMERIC) {
        if (PyFloat_Check(value)) {
            double d = PyFloat_AsDouble(value);
            if (d == -1.0 && PyErr_Occurred()) {
                return NULL;
            }
            return PyComplex_FromDoubles(d, 0.0);
        }
        if (PyLong_Check(value)) {
            PyObject *converted = PyNumber_Float(value);
            if (converted == NULL) {
                if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
                    PyErr_Clear();
                    dcast_err_set_type(err, "complex", value);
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
    }
    if ((rules & DCAST_R_COMPLEX_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *parsed = PyObject_CallFunctionObjArgs(
            (PyObject *)&PyComplex_Type, value, NULL
        );
        if (parsed != NULL) {
            return parsed;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_type(err, "complex", value);
            return NULL;
        }
        return NULL;
    }
    dcast_err_set_type(err, "complex", value);
    return NULL;
}

static PyObject *
cast_str(PyObject *value, DcastRules rules, DcastError *err)
{
    if (PyUnicode_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    /* Specific beats fallback: decode bytes/bytearray as UTF-8 when STR_FROM_BYTES is set. */
    if (rules & DCAST_R_STR_FROM_BYTES) {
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
                dcast_err_set_type(err, "str", value);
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
                dcast_err_set_type(err, "str", value);
                return NULL;
            }
            return NULL;
        }
    }
    if (dcast_is_bool(value)) {
        if (rules & (DCAST_R_STR_FROM_BOOL | DCAST_R_STR_FROM_ANY)) {
            return PyObject_Str(value);
        }
        dcast_err_set_type(err, "str", value);
        return NULL;
    }
    if ((rules & DCAST_R_STR_FROM_NUMERIC) &&
        (PyLong_Check(value) || PyFloat_Check(value) || PyComplex_Check(value))) {
        return PyObject_Str(value);
    }
    if (rules & DCAST_R_STR_FROM_ANY) {
        return PyObject_Str(value);
    }
    dcast_err_set_type(err, "str", value);
    return NULL;
}

static PyObject *
cast_bytes(PyObject *value, DcastRules rules, DcastError *err)
{
    if (PyBytes_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if ((rules & DCAST_R_BYTES_FROM_BYTEARRAY) && PyByteArray_Check(value)) {
        const char *buf = PyByteArray_AsString(value);
        Py_ssize_t len = PyByteArray_Size(value);
        return PyBytes_FromStringAndSize(buf, len);
    }
    if ((rules & DCAST_R_BYTES_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *encoded = PyUnicode_AsUTF8String(value);
        if (encoded != NULL) {
            return encoded;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) {
            PyErr_Clear();
            dcast_err_set_type(err, "bytes", value);
            return NULL;
        }
        return NULL;
    }
    dcast_err_set_type(err, "bytes", value);
    return NULL;
}

static PyObject *
cast_bytearray(PyObject *value, DcastRules rules, DcastError *err)
{
    if (PyByteArray_Check(value)) {
        Py_INCREF(value);
        return value;
    }
    if ((rules & DCAST_R_BYTEARRAY_FROM_BYTES) && PyBytes_Check(value)) {
        char *buf = NULL;
        Py_ssize_t len = 0;
        if (PyBytes_AsStringAndSize(value, &buf, &len) < 0) {
            return NULL;
        }
        return PyByteArray_FromStringAndSize(buf, len);
    }
    if ((rules & DCAST_R_BYTEARRAY_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *encoded = PyUnicode_AsUTF8String(value);
        if (encoded == NULL) {
            if (PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) {
                PyErr_Clear();
                dcast_err_set_type(err, "bytearray", value);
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
    dcast_err_set_type(err, "bytearray", value);
    return NULL;
}

static PyObject *
cast_list_from_iter(PyObject *iter, const DcastSpec *item_spec,
                    DcastRules rules, DcastError *err)
{
    PyObject *out = PyList_New(0);
    if (out == NULL) {
        return NULL;
    }

    PyObject *item = NULL;
    Py_ssize_t idx = 0;
    while ((item = PyIter_Next(iter)) != NULL) {
        PyObject *casted = dcast_datacast_spec(item, item_spec, rules, err);
        Py_DECREF(item);
        if (casted == NULL) {
            dcast_err_push_index(err, idx);
            Py_DECREF(out);
            return NULL;
        }
        if (PyList_Append(out, casted) < 0) {
            Py_DECREF(casted);
            Py_DECREF(out);
            return NULL;
        }
        Py_DECREF(casted);
        idx++;
    }
    if (PyErr_Occurred()) {
        Py_DECREF(out);
        return NULL;
    }
    return out;
}

static PyObject *
cast_list(PyObject *value, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    const DcastSpec *item_spec = spec->data.list.item;

    int is_list = PyList_Check(value);
    int is_tuple = !is_list && PyTuple_Check(value) &&
                   (rules & (DCAST_R_LIST_FROM_TUPLE | DCAST_R_LIST_FROM_ITER));
    if (is_list || is_tuple) {
        Py_ssize_t n = is_list ? PyList_Size(value) : PyTuple_Size(value);
        PyObject *out = PyList_New(n);
        if (out == NULL) {
            return NULL;
        }
        for (Py_ssize_t i = 0; i < n; i++) {
            PyObject *item = is_list ? PyList_GetItem(value, i)
                                     : PyTuple_GetItem(value, i);
            if (item == NULL) {
                Py_DECREF(out);
                return NULL;
            }
            PyObject *casted = dcast_datacast_spec(item, item_spec, rules, err);
            if (casted == NULL) {
                dcast_err_push_index(err, i);
                Py_DECREF(out);
                return NULL;
            }
            /* PyList_SetItem steals reference to casted. */
            PyList_SetItem(out, i, casted);
        }
        return out;
    }

    PyObject *iter = NULL;
    if (PyAnySet_Check(value) &&
        (rules & (DCAST_R_LIST_FROM_SET | DCAST_R_LIST_FROM_ITER))) {
        iter = PyObject_GetIter(value);
    } else if (PyUnicode_Check(value) && (rules & DCAST_R_LIST_FROM_STR)) {
        iter = PyObject_GetIter(value);
    } else if (rules & DCAST_R_LIST_FROM_ITER) {
        iter = get_generic_iter(value);
    }

    if (iter == NULL) {
        if (PyErr_Occurred()) {
            return NULL;
        }
        dcast_err_set_type(err, "list", value);
        return NULL;
    }

    PyObject *out = cast_list_from_iter(iter, item_spec, rules, err);
    Py_DECREF(iter);
    return out;
}

static PyObject *
cast_tuple_var(PyObject *value, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    const DcastSpec *item_spec = spec->data.tuple_var.item;

    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && PyList_Check(value) &&
                  (rules & (DCAST_R_TUPLE_FROM_LIST | DCAST_R_TUPLE_FROM_ITER));
    if (is_tuple || is_list) {
        Py_ssize_t n = is_tuple ? PyTuple_Size(value) : PyList_Size(value);
        PyObject *out = PyTuple_New(n);
        if (out == NULL) {
            return NULL;
        }
        for (Py_ssize_t i = 0; i < n; i++) {
            PyObject *item = is_tuple ? PyTuple_GetItem(value, i)
                                      : PyList_GetItem(value, i);
            if (item == NULL) {
                Py_DECREF(out);
                return NULL;
            }
            PyObject *casted = dcast_datacast_spec(item, item_spec, rules, err);
            if (casted == NULL) {
                dcast_err_push_index(err, i);
                Py_DECREF(out);
                return NULL;
            }
            /* PyTuple_SetItem steals reference to casted. */
            PyTuple_SetItem(out, i, casted);
        }
        return out;
    }

    PyObject *iter = NULL;
    if (PyAnySet_Check(value) &&
        (rules & (DCAST_R_TUPLE_FROM_SET | DCAST_R_TUPLE_FROM_ITER))) {
        iter = PyObject_GetIter(value);
    } else if (PyUnicode_Check(value) && (rules & DCAST_R_TUPLE_FROM_STR)) {
        iter = PyObject_GetIter(value);
    } else if (rules & DCAST_R_TUPLE_FROM_ITER) {
        iter = get_generic_iter(value);
    }

    if (iter == NULL) {
        if (PyErr_Occurred()) {
            return NULL;
        }
        dcast_err_set_type(err, "tuple", value);
        return NULL;
    }

    PyObject *tmp = cast_list_from_iter(iter, item_spec, rules, err);
    Py_DECREF(iter);
    if (tmp == NULL) {
        return NULL;
    }
    PyObject *out = PyList_AsTuple(tmp);
    Py_DECREF(tmp);
    return out;
}

static PyObject *
cast_tuple_fixed(PyObject *value, const DcastSpec *spec,
                 DcastRules rules, DcastError *err)
{
    Py_ssize_t count = spec->data.tuple_fixed.count;
    DcastSpec **items = spec->data.tuple_fixed.items;

    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && PyList_Check(value) &&
                  (rules & (DCAST_R_TUPLE_FROM_LIST | DCAST_R_TUPLE_FROM_ITER));
    if (is_tuple || is_list) {
        Py_ssize_t n = is_tuple ? PyTuple_Size(value) : PyList_Size(value);
        if (n != count) {
            dcast_err_set_msg(err,
                              "Expected tuple of length %zd, got length %zd", count, n);
            return NULL;
        }
        PyObject *out = PyTuple_New(count);
        if (out == NULL) {
            return NULL;
        }
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = is_tuple ? PyTuple_GetItem(value, i)
                                      : PyList_GetItem(value, i);
            if (item == NULL) {
                Py_DECREF(out);
                return NULL;
            }
            PyObject *casted = dcast_datacast_spec(item, items[i], rules, err);
            if (casted == NULL) {
                dcast_err_push_index(err, i);
                Py_DECREF(out);
                return NULL;
            }
            /* PyTuple_SetItem steals reference to casted. */
            PyTuple_SetItem(out, i, casted);
        }
        return out;
    }

    PyObject *iter = NULL;
    if (PyAnySet_Check(value) &&
        (rules & (DCAST_R_TUPLE_FROM_SET | DCAST_R_TUPLE_FROM_ITER))) {
        iter = PyObject_GetIter(value);
    } else if (PyUnicode_Check(value) && (rules & DCAST_R_TUPLE_FROM_STR)) {
        iter = PyObject_GetIter(value);
    } else if (rules & DCAST_R_TUPLE_FROM_ITER) {
        iter = get_generic_iter(value);
    }

    if (iter == NULL) {
        if (PyErr_Occurred()) {
            return NULL;
        }
        dcast_err_set_type(err, "tuple", value);
        return NULL;
    }

    PyObject *out = PyTuple_New(count);
    if (out == NULL) {
        Py_DECREF(iter);
        return NULL;
    }

    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = PyIter_Next(iter);
        if (item == NULL) {
            Py_DECREF(iter);
            Py_DECREF(out);
            if (PyErr_Occurred()) {
                return NULL;
            }
            dcast_err_set_msg(err,
                              "Expected tuple of length %zd, got length %zd", count, i);
            return NULL;
        }
        PyObject *casted = dcast_datacast_spec(item, items[i], rules, err);
        Py_DECREF(item);
        if (casted == NULL) {
            dcast_err_push_index(err, i);
            Py_DECREF(iter);
            Py_DECREF(out);
            return NULL;
        }
        PyTuple_SetItem(out, i, casted);
    }

    PyObject *extra = PyIter_Next(iter);
    Py_DECREF(iter);
    if (extra != NULL) {
        Py_DECREF(extra);
        Py_DECREF(out);
        dcast_err_set_msg(err,
                          "Expected tuple of length %zd, got more items", count);
        return NULL;
    }
    if (PyErr_Occurred()) {
        Py_DECREF(out);
        return NULL;
    }
    return out;
}

static PyObject *
cast_set_like(PyObject *value, const DcastSpec *item_spec, int is_frozen,
              DcastRules rules, DcastError *err)
{
    const char *expected = is_frozen ? "frozenset" : "set";
    int exact = is_frozen ? PyFrozenSet_Check(value) : PySet_Check(value);
    PyObject *iter = NULL;

    if (exact) {
        iter = PyObject_GetIter(value);
    } else if (PyAnySet_Check(value) &&
               (rules & (DCAST_R_SET_FROM_ANYSET | DCAST_R_SET_FROM_ITER))) {
        iter = PyObject_GetIter(value);
    } else if (PyList_Check(value) &&
               (rules & (DCAST_R_SET_FROM_LIST | DCAST_R_SET_FROM_ITER))) {
        iter = PyObject_GetIter(value);
    } else if (PyTuple_Check(value) &&
               (rules & (DCAST_R_SET_FROM_TUPLE | DCAST_R_SET_FROM_ITER))) {
        iter = PyObject_GetIter(value);
    } else if (PyUnicode_Check(value) && (rules & DCAST_R_SET_FROM_STR)) {
        iter = PyObject_GetIter(value);
    } else if (rules & DCAST_R_SET_FROM_ITER) {
        iter = get_generic_iter(value);
    }

    if (iter == NULL) {
        if (PyErr_Occurred()) {
            return NULL;
        }
        dcast_err_set_type(err, expected, value);
        return NULL;
    }

    PyObject *tmp = PySet_New(NULL);
    if (tmp == NULL) {
        Py_DECREF(iter);
        return NULL;
    }

    PyObject *item = NULL;
    while ((item = PyIter_Next(iter)) != NULL) {
        PyObject *casted = dcast_datacast_spec(item, item_spec, rules, err);
        Py_DECREF(item);
        if (casted == NULL) {
            dcast_err_push_set_item(err);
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
                dcast_err_set_type(err, "hashable item", casted);
                dcast_err_push_set_item(err);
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
cast_dict_entry(PyObject *out, PyObject *k, PyObject *v,
                const DcastSpec *key_spec, const DcastSpec *val_spec,
                DcastRules rules, DcastError *err)
{
    PyObject *cast_k = dcast_datacast_spec(k, key_spec, rules, err);
    if (cast_k == NULL) {
        dcast_err_push_dict_key(err, k);
        return NULL;
    }
    PyObject *cast_v = dcast_datacast_spec(v, val_spec, rules, err);
    if (cast_v == NULL) {
        dcast_err_push_key(err, k);
        Py_DECREF(cast_k);
        return NULL;
    }
    int rc = PyDict_SetItem(out, cast_k, cast_v);
    if (rc < 0) {
        int is_unhashable = PyErr_ExceptionMatches(PyExc_TypeError);
        if (is_unhashable) {
            PyErr_Clear();
            dcast_err_set_type(err, "hashable key", cast_k);
            dcast_err_push_dict_key(err, k);
        }
        Py_DECREF(cast_k);
        Py_DECREF(cast_v);
        return NULL;
    }
    Py_DECREF(cast_k);
    Py_DECREF(cast_v);
    return out;
}

static PyObject *
cast_dict(PyObject *value, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    const DcastSpec *key_spec = spec->data.dict.key;
    const DcastSpec *val_spec = spec->data.dict.value;

    if (PyDict_Check(value)) {
        PyObject *out = PyDict_New();
        if (out == NULL) {
            return NULL;
        }
        PyObject *k = NULL;
        PyObject *v = NULL;
        Py_ssize_t pos = 0;
        while (PyDict_Next(value, &pos, &k, &v)) {
            if (cast_dict_entry(out, k, v, key_spec, val_spec, rules, err) == NULL) {
                Py_DECREF(out);
                return NULL;
            }
        }
        return out;
    }

    if (rules & DCAST_R_DICT_FROM_MAP) {
        int is_mapping = PyObject_IsInstance(value, DcastMappingABC);
        if (is_mapping < 0) {
            return NULL;
        }
        if (is_mapping) {
            PyObject *items = PyMapping_Items(value);
            if (items == NULL) {
                return NULL;
            }
            PyObject *iter = PyObject_GetIter(items);
            Py_DECREF(items);
            if (iter == NULL) {
                return NULL;
            }
            PyObject *out = PyDict_New();
            if (out == NULL) {
                Py_DECREF(iter);
                return NULL;
            }
            PyObject *pair = NULL;
            while ((pair = PyIter_Next(iter)) != NULL) {
                if (!PyTuple_Check(pair) || PyTuple_Size(pair) != 2) {
                    dcast_err_set_type(err, "key-value pair", pair);
                    Py_DECREF(pair);
                    Py_DECREF(iter);
                    Py_DECREF(out);
                    return NULL;
                }
                PyObject *k = PyTuple_GetItem(pair, 0);
                PyObject *v = PyTuple_GetItem(pair, 1);
                PyObject *ok = cast_dict_entry(out, k, v, key_spec, val_spec, rules, err);
                Py_DECREF(pair);
                if (ok == NULL) {
                    Py_DECREF(iter);
                    Py_DECREF(out);
                    return NULL;
                }
            }
            Py_DECREF(iter);
            if (PyErr_Occurred()) {
                Py_DECREF(out);
                return NULL;
            }
            return out;
        }
    }

    if (rules & DCAST_R_DICT_FROM_ITER) {
        PyObject *iter = get_generic_iter(value);
        if (iter == NULL) {
            if (PyErr_Occurred()) {
                return NULL;
            }
            dcast_err_set_type(err, "dict", value);
            return NULL;
        }
        PyObject *out = PyDict_New();
        if (out == NULL) {
            Py_DECREF(iter);
            return NULL;
        }
        PyObject *pair = NULL;
        Py_ssize_t idx = 0;
        while ((pair = PyIter_Next(iter)) != NULL) {
            PyObject *k = NULL;
            PyObject *v = NULL;
            if (PyTuple_Check(pair) && PyTuple_Size(pair) == 2) {
                k = PyTuple_GetItem(pair, 0);
                v = PyTuple_GetItem(pair, 1);
            } else if (PyList_Check(pair) && PyList_Size(pair) == 2) {
                k = PyList_GetItem(pair, 0);
                v = PyList_GetItem(pair, 1);
            } else {
                dcast_err_set_type(err, "2-element tuple or list", pair);
                dcast_err_push_index(err, idx);
                Py_DECREF(pair);
                Py_DECREF(iter);
                Py_DECREF(out);
                return NULL;
            }
            PyObject *ok = cast_dict_entry(out, k, v, key_spec, val_spec, rules, err);
            Py_DECREF(pair);
            if (ok == NULL) {
                Py_DECREF(iter);
                Py_DECREF(out);
                return NULL;
            }
            idx++;
        }
        Py_DECREF(iter);
        if (PyErr_Occurred()) {
            Py_DECREF(out);
            return NULL;
        }
        return out;
    }

    dcast_err_set_type(err, "dict", value);
    return NULL;
}

static PyObject *
cast_union(PyObject *value, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;

    /* Pass 1: try exact match (Rule.NONE) first. */
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *res = dcast_datacast_spec(value, items[i], DCAST_RULES_NONE, NULL);
        if (res != NULL) {
            return res;
        }
        if (PyErr_Occurred()) {
            return NULL;
        }
    }

    /* Pass 2: if coercion rules are enabled, try declared order with rules. */
    if (rules != DCAST_RULES_NONE) {
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *res = dcast_datacast_spec(value, items[i], rules, NULL);
            if (res != NULL) {
                return res;
            }
            if (PyErr_Occurred()) {
                return NULL;
            }
        }
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static int
key_in_record_fields(PyObject *key, const DcastField *fields, Py_ssize_t count)
{
    for (Py_ssize_t i = 0; i < count; i++) {
        int eq = PyObject_RichCompareBool(key, fields[i].name, Py_EQ);
        if (eq != 0) {
            return eq;
        }
    }
    return 0;
}

static int
key_in_td_fields(PyObject *key, const DcastTypedDictField *fields, Py_ssize_t count)
{
    for (Py_ssize_t i = 0; i < count; i++) {
        int eq = PyObject_RichCompareBool(key, fields[i].name, Py_EQ);
        if (eq != 0) {
            return eq;
        }
    }
    return 0;
}

/* Returns 1 if no extra keys, 0 if extra key found (error set), -1 on Python exception. */
static int
check_extra_keys_record(PyObject *mapping, int is_dict,
                        const DcastField *fields, Py_ssize_t count,
                        DcastError *err)
{
    if (is_dict) {
        PyObject *k = NULL;
        PyObject *v = NULL;
        Py_ssize_t pos = 0;
        while (PyDict_Next(mapping, &pos, &k, &v)) {
            int found = key_in_record_fields(k, fields, count);
            if (found < 0) {
                return -1;
            }
            if (!found) {
                dcast_err_set_msg(err, "Unexpected key %R", k);
                return 0;
            }
        }
        return 1;
    }

    PyObject *keys = PyMapping_Keys(mapping);
    if (keys == NULL) {
        return -1;
    }
    PyObject *iter = PyObject_GetIter(keys);
    Py_DECREF(keys);
    if (iter == NULL) {
        return -1;
    }
    PyObject *k = NULL;
    while ((k = PyIter_Next(iter)) != NULL) {
        int found = key_in_record_fields(k, fields, count);
        if (found <= 0) {
            if (found == 0) {
                dcast_err_set_msg(err, "Unexpected key %R", k);
            }
            Py_DECREF(k);
            Py_DECREF(iter);
            return found;
        }
        Py_DECREF(k);
    }
    Py_DECREF(iter);
    if (PyErr_Occurred()) {
        return -1;
    }
    return 1;
}

static int
check_extra_keys_td(PyObject *mapping, int is_dict,
                    const DcastTypedDictField *fields, Py_ssize_t count,
                    DcastError *err)
{
    if (is_dict) {
        PyObject *k = NULL;
        PyObject *v = NULL;
        Py_ssize_t pos = 0;
        while (PyDict_Next(mapping, &pos, &k, &v)) {
            int found = key_in_td_fields(k, fields, count);
            if (found < 0) {
                return -1;
            }
            if (!found) {
                dcast_err_set_msg(err, "Unexpected key %R", k);
                return 0;
            }
        }
        return 1;
    }

    PyObject *keys = PyMapping_Keys(mapping);
    if (keys == NULL) {
        return -1;
    }
    PyObject *iter = PyObject_GetIter(keys);
    Py_DECREF(keys);
    if (iter == NULL) {
        return -1;
    }
    PyObject *k = NULL;
    while ((k = PyIter_Next(iter)) != NULL) {
        int found = key_in_td_fields(k, fields, count);
        if (found <= 0) {
            if (found == 0) {
                dcast_err_set_msg(err, "Unexpected key %R", k);
            }
            Py_DECREF(k);
            Py_DECREF(iter);
            return found;
        }
        Py_DECREF(k);
    }
    Py_DECREF(iter);
    if (PyErr_Occurred()) {
        return -1;
    }
    return 1;
}

static PyObject *
cast_record_from_container(PyObject *value, PyObject *cls,
                           const DcastField *fields, Py_ssize_t count,
                           const DcastSpec *spec, DcastRules rules,
                           DcastRules map_rule, DcastRules seq_rule,
                           DcastRules iter_rule, DcastError *err)
{
    if (rules & map_rule) {
        if (PyDict_Check(value)) {
            if (!(rules & DCAST_R_IGNORE_EXTRA_KEYS)) {
                int ok = check_extra_keys_record(value, 1, fields, count, err);
                if (ok <= 0) {
                    return NULL;
                }
            }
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
                        dcast_err_set_msg(err,
                                          "Missing required field %R", fields[i].name);
                        return NULL;
                    }
                    continue;
                }
                PyObject *casted = dcast_datacast_spec(item, fields[i].spec, rules, err);
                if (casted == NULL) {
                    dcast_err_push_field(err, fields[i].name);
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
            if (!(rules & DCAST_R_IGNORE_EXTRA_KEYS)) {
                int ok = check_extra_keys_record(value, 0, fields, count, err);
                if (ok <= 0) {
                    return NULL;
                }
            }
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
                            dcast_err_set_msg(err,
                                              "Missing required field %R", fields[i].name);
                            return NULL;
                        }
                        continue;
                    }
                    Py_DECREF(kwargs);
                    return NULL;
                }
                PyObject *casted = dcast_datacast_spec(item, fields[i].spec, rules, err);
                Py_DECREF(item);
                if (casted == NULL) {
                    dcast_err_push_field(err, fields[i].name);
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
    }

    if ((rules & (seq_rule | iter_rule)) &&
        (PyList_Check(value) || PyTuple_Check(value))) {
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
                    dcast_err_set_msg(
                        err, "Missing required keyword-only field %R", fields[i].name);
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
                PyObject *casted = dcast_datacast_spec(item, fields[i].spec, rules, err);
                if (casted == NULL) {
                    dcast_err_push_field(err, fields[i].name);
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
                dcast_err_set_msg(err, "Missing required field %R", fields[i].name);
                return NULL;
            }
        }
        if (pos_idx < seq_len) {
            Py_DECREF(kwargs);
            dcast_err_set_msg(
                err, "Too many positional items: got %zd, expected at most %zd",
                seq_len, pos_idx);
            return NULL;
        }
        PyObject *res = dcast_call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    if (rules & iter_rule) {
        PyObject *iter = get_generic_iter(value);
        if (iter == NULL) {
            if (PyErr_Occurred()) {
                return NULL;
            }
            dcast_err_set_spec(err, spec, value);
            return NULL;
        }
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            Py_DECREF(iter);
            return NULL;
        }
        int exhausted = 0;
        Py_ssize_t pos_count = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            if (fields[i].kw_only) {
                if (!fields[i].has_default) {
                    Py_DECREF(kwargs);
                    Py_DECREF(iter);
                    dcast_err_set_msg(
                        err, "Missing required keyword-only field %R", fields[i].name);
                    return NULL;
                }
                continue;
            }
            PyObject *item = exhausted ? NULL : PyIter_Next(iter);
            if (item == NULL) {
                if (PyErr_Occurred()) {
                    Py_DECREF(kwargs);
                    Py_DECREF(iter);
                    return NULL;
                }
                exhausted = 1;
                if (!fields[i].has_default) {
                    Py_DECREF(kwargs);
                    Py_DECREF(iter);
                    dcast_err_set_msg(err, "Missing required field %R", fields[i].name);
                    return NULL;
                }
                continue;
            }
            PyObject *casted = dcast_datacast_spec(item, fields[i].spec, rules, err);
            Py_DECREF(item);
            if (casted == NULL) {
                dcast_err_push_field(err, fields[i].name);
                Py_DECREF(kwargs);
                Py_DECREF(iter);
                return NULL;
            }
            if (PyDict_SetItem(kwargs, fields[i].name, casted) < 0) {
                Py_DECREF(casted);
                Py_DECREF(kwargs);
                Py_DECREF(iter);
                return NULL;
            }
            Py_DECREF(casted);
            pos_count++;
        }
        if (!exhausted) {
            PyObject *extra = PyIter_Next(iter);
            if (extra != NULL) {
                Py_DECREF(extra);
                Py_DECREF(kwargs);
                Py_DECREF(iter);
                dcast_err_set_msg(
                    err, "Too many positional items: expected at most %zd", pos_count);
                return NULL;
            }
            if (PyErr_Occurred()) {
                Py_DECREF(kwargs);
                Py_DECREF(iter);
                return NULL;
            }
        }
        Py_DECREF(iter);
        PyObject *res = dcast_call_dataclass(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_dataclass(PyObject *value, const DcastSpec *spec,
               DcastRules rules, DcastError *err)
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
                    dcast_err_set_msg(err, "Missing field %R", fields[i].name);
                }
                return NULL;
            }
            PyObject *casted = dcast_datacast_spec(attr, fields[i].spec, rules, err);
            if (casted == NULL) {
                dcast_err_push_field(err, fields[i].name);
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

    return cast_record_from_container(
        value, cls, fields, count, spec, rules,
        DCAST_R_DATACLASS_FROM_MAP, DCAST_R_DATACLASS_FROM_SEQ,
        DCAST_R_DATACLASS_FROM_ITER, err);
}

static PyObject *
cast_literal(PyObject *value, const DcastSpec *spec, DcastError *err)
{
    int ok = dcast_literal_matches(value, spec);
    if (ok < 0) {
        return NULL;
    }
    if (ok) {
        Py_INCREF(value);
        return value;
    }
    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_enum(PyObject *value, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.enum_.cls;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if (rules & DCAST_R_ENUM_FROM_VALUE) {
        PyObject *res = PyObject_CallFunctionObjArgs(cls, value, NULL);
        if (res != NULL) {
            return res;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError) ||
            PyErr_ExceptionMatches(PyExc_TypeError)) {
            PyErr_Clear();
        } else {
            return NULL;
        }
    }

    if ((rules & DCAST_R_ENUM_FROM_NAME) && PyUnicode_Check(value)) {
        PyObject *res = PyObject_GetItem(cls, value);
        if (res != NULL) {
            return res;
        }
        if (PyErr_ExceptionMatches(PyExc_KeyError)) {
            PyErr_Clear();
        } else {
            return NULL;
        }
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_typeddict_from_dict(PyObject *dict_val, const DcastSpec *spec,
                         DcastRules rules, DcastError *err)
{
    const DcastTypedDictField *fields = spec->data.typeddict.fields;
    Py_ssize_t count = spec->data.typeddict.count;

    if (!(rules & DCAST_R_IGNORE_EXTRA_KEYS)) {
        int ok = check_extra_keys_td(dict_val, 1, fields, count, err);
        if (ok <= 0) {
            return NULL;
        }
    }

    PyObject *out = PyDict_New();
    if (out == NULL) {
        return NULL;
    }
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = PyDict_GetItemWithError(dict_val, fields[i].name);
        if (item == NULL) {
            if (PyErr_Occurred()) {
                Py_DECREF(out);
                return NULL;
            }
            if (fields[i].required) {
                Py_DECREF(out);
                dcast_err_set_msg(err, "Missing required key %R", fields[i].name);
                return NULL;
            }
            continue;
        }
        PyObject *casted = dcast_datacast_spec(item, fields[i].spec, rules, err);
        if (casted == NULL) {
            dcast_err_push_key(err, fields[i].name);
            Py_DECREF(out);
            return NULL;
        }
        if (PyDict_SetItem(out, fields[i].name, casted) < 0) {
            Py_DECREF(casted);
            Py_DECREF(out);
            return NULL;
        }
        Py_DECREF(casted);
    }
    return out;
}

static PyObject *
cast_typeddict(PyObject *value, const DcastSpec *spec,
               DcastRules rules, DcastError *err)
{
    if (PyDict_Check(value)) {
        return cast_typeddict_from_dict(value, spec, rules, err);
    }

    if (rules & DCAST_R_DICT_FROM_MAP) {
        int is_mapping = PyObject_IsInstance(value, DcastMappingABC);
        if (is_mapping < 0) {
            return NULL;
        }
        if (is_mapping) {
            const DcastTypedDictField *fields = spec->data.typeddict.fields;
            Py_ssize_t count = spec->data.typeddict.count;
            if (!(rules & DCAST_R_IGNORE_EXTRA_KEYS)) {
                int ok = check_extra_keys_td(value, 0, fields, count, err);
                if (ok <= 0) {
                    return NULL;
                }
            }
            PyObject *out = PyDict_New();
            if (out == NULL) {
                return NULL;
            }
            for (Py_ssize_t i = 0; i < count; i++) {
                PyObject *item = PyObject_GetItem(value, fields[i].name);
                if (item == NULL) {
                    if (PyErr_ExceptionMatches(PyExc_KeyError)) {
                        PyErr_Clear();
                        if (fields[i].required) {
                            Py_DECREF(out);
                            dcast_err_set_msg(
                                err, "Missing required key %R", fields[i].name);
                            return NULL;
                        }
                        continue;
                    }
                    Py_DECREF(out);
                    return NULL;
                }
                PyObject *casted = dcast_datacast_spec(
                    item, fields[i].spec, rules, err);
                Py_DECREF(item);
                if (casted == NULL) {
                    dcast_err_push_key(err, fields[i].name);
                    Py_DECREF(out);
                    return NULL;
                }
                if (PyDict_SetItem(out, fields[i].name, casted) < 0) {
                    Py_DECREF(casted);
                    Py_DECREF(out);
                    return NULL;
                }
                Py_DECREF(casted);
            }
            return out;
        }
    }

    if (rules & DCAST_R_DICT_FROM_ITER) {
        PyObject *iter = get_generic_iter(value);
        if (iter == NULL) {
            if (PyErr_Occurred()) {
                return NULL;
            }
            dcast_err_set_spec(err, spec, value);
            return NULL;
        }
        PyObject *tmp = PyDict_New();
        if (tmp == NULL) {
            Py_DECREF(iter);
            return NULL;
        }
        PyObject *pair = NULL;
        Py_ssize_t idx = 0;
        while ((pair = PyIter_Next(iter)) != NULL) {
            PyObject *k = NULL;
            PyObject *v = NULL;
            if (PyTuple_Check(pair) && PyTuple_Size(pair) == 2) {
                k = PyTuple_GetItem(pair, 0);
                v = PyTuple_GetItem(pair, 1);
            } else if (PyList_Check(pair) && PyList_Size(pair) == 2) {
                k = PyList_GetItem(pair, 0);
                v = PyList_GetItem(pair, 1);
            } else {
                dcast_err_set_type(err, "2-element tuple or list", pair);
                dcast_err_push_index(err, idx);
                Py_DECREF(pair);
                Py_DECREF(iter);
                Py_DECREF(tmp);
                return NULL;
            }
            if (PyDict_SetItem(tmp, k, v) < 0) {
                int is_unhashable = PyErr_ExceptionMatches(PyExc_TypeError);
                if (is_unhashable) {
                    PyErr_Clear();
                    dcast_err_set_type(err, "hashable key", k);
                    dcast_err_push_dict_key(err, k);
                }
                Py_DECREF(pair);
                Py_DECREF(iter);
                Py_DECREF(tmp);
                return NULL;
            }
            Py_DECREF(pair);
            idx++;
        }
        Py_DECREF(iter);
        if (PyErr_Occurred()) {
            Py_DECREF(tmp);
            return NULL;
        }
        PyObject *out = cast_typeddict_from_dict(tmp, spec, rules, err);
        Py_DECREF(tmp);
        return out;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_namedtuple(PyObject *value, const DcastSpec *spec,
                DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.namedtuple.cls;
    const DcastField *fields = spec->data.namedtuple.fields;
    Py_ssize_t count = spec->data.namedtuple.count;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        if (!PyTuple_Check(value) || PyTuple_Size(value) != count) {
            dcast_err_set_spec(err, spec, value);
            return NULL;
        }
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            return NULL;
        }
        int changed = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = PyTuple_GetItem(value, i);
            if (item == NULL) {
                Py_DECREF(kwargs);
                return NULL;
            }
            PyObject *casted = dcast_datacast_spec(item, fields[i].spec, rules, err);
            if (casted == NULL) {
                dcast_err_push_field(err, fields[i].name);
                Py_DECREF(kwargs);
                return NULL;
            }
            if (casted != item) {
                changed = 1;
            }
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

    return cast_record_from_container(
        value, cls, fields, count, spec, rules,
        DCAST_R_NAMEDTUPLE_FROM_MAP, DCAST_R_NAMEDTUPLE_FROM_SEQ,
        DCAST_R_NAMEDTUPLE_FROM_ITER, err);
}

static PyObject *
call_single_kwarg(PyObject *cls, const char *kw_name, PyObject *arg)
{
    PyObject *kwargs = PyDict_New();
    if (kwargs == NULL) {
        return NULL;
    }
    if (PyDict_SetItemString(kwargs, kw_name, arg) < 0) {
        Py_DECREF(kwargs);
        return NULL;
    }
    PyObject *res = dcast_call_dataclass(cls, kwargs);
    Py_DECREF(kwargs);
    return res;
}

static PyObject *
cast_decimal(PyObject *value, const DcastSpec *spec,
             DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_DECIMAL_FROM_BOOL) && dcast_is_bool(value)) {
        PyObject *iv = PyLong_FromLong(value == Py_True ? 1 : 0);
        if (iv == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallFunctionObjArgs(cls, iv, NULL);
        Py_DECREF(iv);
        return res;
    }

    if ((rules & DCAST_R_DECIMAL_FROM_INT) &&
        PyLong_Check(value) && !dcast_is_bool(value)) {
        return PyObject_CallFunctionObjArgs(cls, value, NULL);
    }

    if ((rules & DCAST_R_DECIMAL_FROM_FLOAT) && PyFloat_Check(value)) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return NULL;
        }
        if (!isfinite(d)) {
            dcast_err_set_spec(err, spec, value);
            return NULL;
        }
        PyObject *s = PyObject_Str(value);
        if (s == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallFunctionObjArgs(cls, s, NULL);
        Py_DECREF(s);
        if (res == NULL &&
            (PyErr_ExceptionMatches(PyExc_ArithmeticError) ||
             PyErr_ExceptionMatches(PyExc_ValueError))) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    if ((rules & DCAST_R_DECIMAL_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *stripped = PyObject_CallMethod(value, "strip", NULL);
        if (stripped == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallFunctionObjArgs(cls, stripped, NULL);
        Py_DECREF(stripped);
        if (res == NULL &&
            (PyErr_ExceptionMatches(PyExc_ArithmeticError) ||
             PyErr_ExceptionMatches(PyExc_ValueError))) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_uuid(PyObject *value, const DcastSpec *spec,
          DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_UUID_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *stripped = PyObject_CallMethod(value, "strip", NULL);
        if (stripped == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallFunctionObjArgs(cls, stripped, NULL);
        Py_DECREF(stripped);
        if (res == NULL && PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    if ((rules & DCAST_R_UUID_FROM_BYTES) &&
        (PyBytes_Check(value) || PyByteArray_Check(value))) {
        PyObject *b = PyBytes_Check(value) ? (Py_INCREF(value), value)
                                           : PyBytes_FromObject(value);
        if (b == NULL) {
            return NULL;
        }
        if (PyBytes_Size(b) != 16) {
            Py_DECREF(b);
            dcast_err_set_spec(err, spec, value);
            return NULL;
        }
        PyObject *res = call_single_kwarg(cls, "bytes", b);
        Py_DECREF(b);
        if (res == NULL && PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    if ((rules & DCAST_R_UUID_FROM_INT) &&
        PyLong_Check(value) && !dcast_is_bool(value)) {
        PyObject *res = call_single_kwarg(cls, "int", value);
        if (res == NULL && PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_path(PyObject *value, const DcastSpec *spec,
          DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_PATH_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *res = PyObject_CallFunctionObjArgs(cls, value, NULL);
        if (res == NULL &&
            (PyErr_ExceptionMatches(PyExc_ValueError) ||
             PyErr_ExceptionMatches(PyExc_TypeError))) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_datetime(PyObject *value, const DcastSpec *spec,
              DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;
    PyObject *date_cls = spec->data.stdlib.aux1;
    PyObject *utc = spec->data.stdlib.aux2;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_DATETIME_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *stripped = PyObject_CallMethod(value, "strip", NULL);
        if (stripped == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallMethod(cls, "fromisoformat", "O", stripped);
        Py_DECREF(stripped);
        if (res == NULL && PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    if (rules & DCAST_R_DATETIME_FROM_DATE) {
        int is_date = PyObject_IsInstance(value, date_cls);
        if (is_date < 0) {
            return NULL;
        }
        if (is_date) {
            PyObject *year = PyObject_GetAttrString(value, "year");
            PyObject *month = PyObject_GetAttrString(value, "month");
            PyObject *day = PyObject_GetAttrString(value, "day");
            if (year == NULL || month == NULL || day == NULL) {
                Py_XDECREF(year);
                Py_XDECREF(month);
                Py_XDECREF(day);
                return NULL;
            }
            PyObject *res = PyObject_CallFunctionObjArgs(cls, year, month, day, NULL);
            Py_DECREF(year);
            Py_DECREF(month);
            Py_DECREF(day);
            return res;
        }
    }

    if ((rules & DCAST_R_DATETIME_FROM_TIMESTAMP) &&
        ((PyLong_Check(value) && !dcast_is_bool(value)) || PyFloat_Check(value))) {
        if (PyFloat_Check(value)) {
            double d = PyFloat_AsDouble(value);
            if (d == -1.0 && PyErr_Occurred()) {
                return NULL;
            }
            if (!isfinite(d)) {
                dcast_err_set_spec(err, spec, value);
                return NULL;
            }
        }
        PyObject *res = PyObject_CallMethod(cls, "fromtimestamp", "OO", value, utc);
        if (res == NULL &&
            (PyErr_ExceptionMatches(PyExc_OverflowError) ||
             PyErr_ExceptionMatches(PyExc_OSError) ||
             PyErr_ExceptionMatches(PyExc_ValueError))) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_date(PyObject *value, const DcastSpec *spec,
          DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;
    PyObject *datetime_cls = spec->data.stdlib.aux1;

    int is_dt = PyObject_IsInstance(value, datetime_cls);
    if (is_dt < 0) {
        return NULL;
    }
    if (is_dt) {
        if (rules & DCAST_R_DATE_FROM_DATETIME) {
            return PyObject_CallMethod(value, "date", NULL);
        }
        dcast_err_set_spec(err, spec, value);
        return NULL;
    }

    int is_date = PyObject_IsInstance(value, cls);
    if (is_date < 0) {
        return NULL;
    }
    if (is_date) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_DATE_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *stripped = PyObject_CallMethod(value, "strip", NULL);
        if (stripped == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallMethod(cls, "fromisoformat", "O", stripped);
        Py_DECREF(stripped);
        if (res == NULL && PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_time(PyObject *value, const DcastSpec *spec,
          DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_TIME_FROM_STR) && PyUnicode_Check(value)) {
        PyObject *stripped = PyObject_CallMethod(value, "strip", NULL);
        if (stripped == NULL) {
            return NULL;
        }
        PyObject *res = PyObject_CallMethod(cls, "fromisoformat", "O", stripped);
        Py_DECREF(stripped);
        if (res == NULL && PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

static PyObject *
cast_timedelta(PyObject *value, const DcastSpec *spec,
               DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.stdlib.cls;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(value);
        return value;
    }

    if ((rules & DCAST_R_TIMEDELTA_FROM_NUMERIC) &&
        ((PyLong_Check(value) && !dcast_is_bool(value)) || PyFloat_Check(value))) {
        if (PyFloat_Check(value)) {
            double d = PyFloat_AsDouble(value);
            if (d == -1.0 && PyErr_Occurred()) {
                return NULL;
            }
            if (!isfinite(d)) {
                dcast_err_set_spec(err, spec, value);
                return NULL;
            }
        }
        PyObject *res = call_single_kwarg(cls, "seconds", value);
        if (res == NULL &&
            (PyErr_ExceptionMatches(PyExc_OverflowError) ||
             PyErr_ExceptionMatches(PyExc_ValueError))) {
            PyErr_Clear();
            dcast_err_set_spec(err, spec, value);
        }
        return res;
    }

    dcast_err_set_spec(err, spec, value);
    return NULL;
}

PyObject *
dcast_datacast_spec(PyObject *value, const DcastSpec *spec,
                    DcastRules rules, DcastError *err)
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
                dcast_err_set_type(err, "None", value);
            }
            break;
        case SPEC_BOOL:
            result = cast_bool(value, rules, err);
            break;
        case SPEC_INT:
            result = cast_int(value, rules, err);
            break;
        case SPEC_FLOAT:
            result = cast_float(value, rules, err);
            break;
        case SPEC_STR:
            result = cast_str(value, rules, err);
            break;
        case SPEC_BYTES:
            result = cast_bytes(value, rules, err);
            break;
        case SPEC_BYTEARRAY:
            result = cast_bytearray(value, rules, err);
            break;
        case SPEC_COMPLEX:
            result = cast_complex(value, rules, err);
            break;
        case SPEC_LIST:
            result = cast_list(value, spec, rules, err);
            break;
        case SPEC_TUPLE_VAR:
            result = cast_tuple_var(value, spec, rules, err);
            break;
        case SPEC_TUPLE_FIXED:
            result = cast_tuple_fixed(value, spec, rules, err);
            break;
        case SPEC_SET:
            result = cast_set_like(value, spec->data.set.item, 0, rules, err);
            break;
        case SPEC_FROZENSET:
            result = cast_set_like(value, spec->data.frozenset.item, 1, rules, err);
            break;
        case SPEC_DICT:
            result = cast_dict(value, spec, rules, err);
            break;
        case SPEC_UNION:
            result = cast_union(value, spec, rules, err);
            break;
        case SPEC_DATACLASS:
            result = cast_dataclass(value, spec, rules, err);
            break;
        case SPEC_LITERAL:
            result = cast_literal(value, spec, err);
            break;
        case SPEC_ENUM:
            result = cast_enum(value, spec, rules, err);
            break;
        case SPEC_TYPEDDICT:
            result = cast_typeddict(value, spec, rules, err);
            break;
        case SPEC_NAMEDTUPLE:
            result = cast_namedtuple(value, spec, rules, err);
            break;
        case SPEC_DECIMAL:
            result = cast_decimal(value, spec, rules, err);
            break;
        case SPEC_UUID:
            result = cast_uuid(value, spec, rules, err);
            break;
        case SPEC_PATH:
            result = cast_path(value, spec, rules, err);
            break;
        case SPEC_DATETIME:
            result = cast_datetime(value, spec, rules, err);
            break;
        case SPEC_DATE:
            result = cast_date(value, spec, rules, err);
            break;
        case SPEC_TIME:
            result = cast_time(value, spec, rules, err);
            break;
        case SPEC_TIMEDELTA:
            result = cast_timedelta(value, spec, rules, err);
            break;
    }

    Py_LeaveRecursiveCall();
    return result;
}

PyObject *
dcast_cast_with_default(PyObject *value, const DcastSpec *spec,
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
                    "default must be None or match target type strictly, got %S",
                    type_name);
                Py_DECREF(type_name);
            } else {
                PyErr_Clear();
                PyErr_SetString(
                    PyExc_TypeError,
                    "default must be None or match target type strictly");
            }
            return NULL;
        }
    }

    if (default_val != NULL) {
        PyObject *result = dcast_datacast_spec(value, spec, rules, NULL);
        if (result == NULL && !PyErr_Occurred()) {
            Py_INCREF(default_val);
            return default_val;
        }
        return result;
    }

    DcastError err;
    dcast_err_init(&err);
    PyObject *result = dcast_datacast_spec(value, spec, rules, &err);
    if (result == NULL) {
        if (!PyErr_Occurred()) {
            dcast_err_raise(&err);
        }
        dcast_err_clear(&err);
    }
    return result;
}

PyObject *
dcast_py_datacast(PyObject *self, PyObject *args, PyObject *kwargs)
{
    (void)self;
    static char *kwlist[] = {"value", "target", "rules", "default", NULL};
    PyObject *value = NULL;
    PyObject *target = NULL;
    PyObject *rules_obj = NULL;
    PyObject *default_val = NULL;

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OO|O$O:datacast", kwlist,
            &value, &target, &rules_obj, &default_val)) {
        return NULL;
    }

    DcastRules rules = DCAST_RULES_BASIC;
    if (rules_obj != NULL) {
        if (dcast_parse_rules(rules_obj, &rules) < 0) {
            return NULL;
        }
    }

    DcastSpec *spec = dcast_resolve_spec(target);
    if (spec == NULL) {
        return NULL;
    }

    PyObject *result = dcast_cast_with_default(value, spec, rules, default_val);
    Py_DECREF(spec);
    return result;
}
