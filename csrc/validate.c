#include "validate.h"

#include <math.h>
#include <string.h>

static inline int
is_bool_obj(PyObject *obj)
{
    return obj == Py_True || obj == Py_False;
}

static int
parse_bool_str(PyObject *str_obj)
{
    Py_ssize_t len = 0;
    const char *s = PyUnicode_AsUTF8AndSize(str_obj, &len);
    if (s == NULL) {
        return -1;
    }
    /* Trim ASCII spaces */
    while (len > 0 && (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')) {
        s++;
        len--;
    }
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
                       s[len - 1] == '\n' || s[len - 1] == '\r')) {
        len--;
    }
    if (len == 1) {
        if (s[0] == '1' || s[0] == '0') {
            return 1;
        }
        return 0;
    }
    if (len == 4 &&
        (s[0] == 't' || s[0] == 'T') &&
        (s[1] == 'r' || s[1] == 'R') &&
        (s[2] == 'u' || s[2] == 'U') &&
        (s[3] == 'e' || s[3] == 'E')) {
        return 1;
    }
    if (len == 5 &&
        (s[0] == 'f' || s[0] == 'F') &&
        (s[1] == 'a' || s[1] == 'A') &&
        (s[2] == 'l' || s[2] == 'L') &&
        (s[3] == 's' || s[3] == 'S') &&
        (s[4] == 'e' || s[4] == 'E')) {
        return 1;
    }
    return 0;
}

static int
validate_bool(PyObject *value, int strict)
{
    if (is_bool_obj(value)) {
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyLong_Check(value)) {
        int overflow = 0;
        long v = PyLong_AsLongAndOverflow(value, &overflow);
        if (v == -1 && PyErr_Occurred()) {
            return -1;
        }
        return !overflow && (v == 0 || v == 1);
    }
    if (PyUnicode_Check(value)) {
        return parse_bool_str(value);
    }
    return 0;
}

static int
validate_int(PyObject *value, int strict)
{
    if (PyLong_Check(value)) {
        if (is_bool_obj(value)) {
            return !strict;
        }
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyFloat_Check(value)) {
        double d = PyFloat_AsDouble(value);
        if (d == -1.0 && PyErr_Occurred()) {
            return -1;
        }
        return isfinite(d) && trunc(d) == d;
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyNumber_Long(value);
        if (parsed != NULL) {
            Py_DECREF(parsed);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return 0;
}

static int
validate_float(PyObject *value, int strict)
{
    if (PyFloat_Check(value)) {
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyLong_Check(value) && !is_bool_obj(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted != NULL) {
            Py_DECREF(converted);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyFloat_FromString(value);
        if (parsed != NULL) {
            Py_DECREF(parsed);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return 0;
}

static int
validate_str(PyObject *value, int strict)
{
    if (PyUnicode_Check(value)) {
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyLong_Check(value) || PyFloat_Check(value)) {
        return 1;
    }
    if (PyBytes_Check(value)) {
        char *buf = NULL;
        Py_ssize_t len = 0;
        if (PyBytes_AsStringAndSize(value, &buf, &len) < 0) {
            return -1;
        }
        PyObject *decoded = PyUnicode_DecodeUTF8(buf, len, "strict");
        if (decoded != NULL) {
            Py_DECREF(decoded);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeDecodeError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    if (PyByteArray_Check(value)) {
        const char *buf = PyByteArray_AsString(value);
        Py_ssize_t len = PyByteArray_Size(value);
        PyObject *decoded = PyUnicode_DecodeUTF8(buf, len, "strict");
        if (decoded != NULL) {
            Py_DECREF(decoded);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeDecodeError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return 0;
}

static int
validate_bytes(PyObject *value, int strict)
{
    if (PyBytes_Check(value)) {
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyByteArray_Check(value)) {
        return 1;
    }
    if (PyUnicode_Check(value)) {
        PyObject *encoded = PyUnicode_AsUTF8String(value);
        if (encoded != NULL) {
            Py_DECREF(encoded);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return 0;
}

static int
validate_bytearray(PyObject *value, int strict)
{
    if (PyByteArray_Check(value)) {
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyBytes_Check(value)) {
        return 1;
    }
    if (PyUnicode_Check(value)) {
        PyObject *encoded = PyUnicode_AsUTF8String(value);
        if (encoded != NULL) {
            Py_DECREF(encoded);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_UnicodeEncodeError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return 0;
}

static int
validate_complex(PyObject *value, int strict)
{
    if (PyComplex_Check(value)) {
        return 1;
    }
    if (strict) {
        return 0;
    }
    if (PyFloat_Check(value)) {
        return 1;
    }
    if (PyLong_Check(value) && !is_bool_obj(value)) {
        PyObject *converted = PyNumber_Float(value);
        if (converted != NULL) {
            Py_DECREF(converted);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    if (PyUnicode_Check(value)) {
        PyObject *parsed = PyObject_CallFunctionObjArgs(
            (PyObject *)&PyComplex_Type, value, NULL
        );
        if (parsed != NULL) {
            Py_DECREF(parsed);
            return 1;
        }
        if (PyErr_ExceptionMatches(PyExc_ValueError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return 0;
}

static int
validate_list(PyObject *value, const DcastSpec *spec, int strict)
{
    const DcastSpec *item_spec = spec->data.list.item;
    if (PyList_Check(value)) {
        if (item_spec->kind == SPEC_ANY) {
            return 1;
        }
        Py_ssize_t n = PyList_Size(value);
        for (Py_ssize_t i = 0; i < n; i++) {
            PyObject *item = PyList_GetItem(value, i);
            if (item == NULL) {
                return -1;
            }
            int ok = dcast_validate_spec(item, item_spec, strict);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }
    if (!strict && PyTuple_Check(value)) {
        if (item_spec->kind == SPEC_ANY) {
            return 1;
        }
        Py_ssize_t n = PyTuple_Size(value);
        for (Py_ssize_t i = 0; i < n; i++) {
            PyObject *item = PyTuple_GetItem(value, i);
            if (item == NULL) {
                return -1;
            }
            int ok = dcast_validate_spec(item, item_spec, strict);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }
    return 0;
}

static int
validate_tuple_var(PyObject *value, const DcastSpec *spec, int strict)
{
    const DcastSpec *item_spec = spec->data.tuple_var.item;
    if (PyTuple_Check(value)) {
        if (item_spec->kind == SPEC_ANY) {
            return 1;
        }
        Py_ssize_t n = PyTuple_Size(value);
        for (Py_ssize_t i = 0; i < n; i++) {
            PyObject *item = PyTuple_GetItem(value, i);
            if (item == NULL) {
                return -1;
            }
            int ok = dcast_validate_spec(item, item_spec, strict);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }
    if (!strict && PyList_Check(value)) {
        if (item_spec->kind == SPEC_ANY) {
            return 1;
        }
        Py_ssize_t n = PyList_Size(value);
        for (Py_ssize_t i = 0; i < n; i++) {
            PyObject *item = PyList_GetItem(value, i);
            if (item == NULL) {
                return -1;
            }
            int ok = dcast_validate_spec(item, item_spec, strict);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }
    return 0;
}

static int
validate_tuple_fixed(PyObject *value, const DcastSpec *spec, int strict)
{
    int is_tuple = PyTuple_Check(value);
    int is_list = !is_tuple && !strict && PyList_Check(value);
    if (!is_tuple && !is_list) {
        return 0;
    }

    Py_ssize_t count = spec->data.tuple_fixed.count;
    Py_ssize_t n = is_tuple ? PyTuple_Size(value) : PyList_Size(value);
    if (n != count) {
        return 0;
    }

    DcastSpec **items = spec->data.tuple_fixed.items;
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = is_tuple ? PyTuple_GetItem(value, i)
                                  : PyList_GetItem(value, i);
        if (item == NULL) {
            return -1;
        }
        int ok = dcast_validate_spec(item, items[i], strict);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_set_like(PyObject *value, const DcastSpec *item_spec, int is_frozen, int strict)
{
    int exact = is_frozen ? PyFrozenSet_Check(value) : PySet_Check(value);
    if (!exact) {
        if (strict) {
            return 0;
        }
        if (!PyAnySet_Check(value) && !PyList_Check(value) && !PyTuple_Check(value)) {
            return 0;
        }
    }

    int already_set = PyAnySet_Check(value);
    if (item_spec->kind == SPEC_ANY && already_set) {
        return 1;
    }

    int unhashable_target = (
        item_spec->kind == SPEC_LIST ||
        item_spec->kind == SPEC_DICT ||
        item_spec->kind == SPEC_SET ||
        item_spec->kind == SPEC_BYTEARRAY
    );

    PyObject *iter = PyObject_GetIter(value);
    if (iter == NULL) {
        return -1;
    }
    PyObject *item = NULL;
    while ((item = PyIter_Next(iter)) != NULL) {
        if (unhashable_target) {
            Py_DECREF(item);
            Py_DECREF(iter);
            return 0;
        }
        if (item_spec->kind == SPEC_ANY) {
            if (PyObject_Hash(item) == -1) {
                Py_DECREF(item);
                Py_DECREF(iter);
                if (PyErr_ExceptionMatches(PyExc_TypeError)) {
                    PyErr_Clear();
                    return 0;
                }
                return -1;
            }
            Py_DECREF(item);
            continue;
        }
        int ok = dcast_validate_spec(item, item_spec, strict);
        Py_DECREF(item);
        if (ok <= 0) {
            Py_DECREF(iter);
            return ok;
        }
    }
    Py_DECREF(iter);
    if (PyErr_Occurred()) {
        return -1;
    }
    return 1;
}

static int
validate_dict(PyObject *value, const DcastSpec *spec, int strict)
{
    if (!PyDict_Check(value)) {
        return 0;
    }
    const DcastSpec *key_spec = spec->data.dict.key;
    const DcastSpec *val_spec = spec->data.dict.value;
    if (key_spec->kind == SPEC_ANY && val_spec->kind == SPEC_ANY) {
        return 1;
    }

    PyObject *k = NULL;
    PyObject *v = NULL;
    Py_ssize_t pos = 0;
    while (PyDict_Next(value, &pos, &k, &v)) {
        int ok = dcast_validate_spec(k, key_spec, strict);
        if (ok <= 0) {
            return ok;
        }
        ok = dcast_validate_spec(v, val_spec, strict);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_union(PyObject *value, const DcastSpec *spec, int strict)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;
    for (Py_ssize_t i = 0; i < count; i++) {
        int ok = dcast_validate_spec(value, items[i], strict);
        if (ok != 0) {
            return ok;
        }
    }
    return 0;
}

static int
validate_dataclass(PyObject *value, const DcastSpec *spec, int strict)
{
    PyObject *cls = spec->data.dataclass.cls;
    const DcastField *fields = spec->data.dataclass.fields;
    Py_ssize_t count = spec->data.dataclass.count;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst < 0) {
        return -1;
    }
    if (is_inst) {
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *attr = PyObject_GetAttr(value, fields[i].name);
            if (attr == NULL) {
                if (PyErr_ExceptionMatches(PyExc_AttributeError)) {
                    PyErr_Clear();
                    return 0;
                }
                return -1;
            }
            int ok = dcast_validate_spec(attr, fields[i].spec, strict);
            Py_DECREF(attr);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }

    if (PyDict_Check(value)) {
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = PyDict_GetItemWithError(value, fields[i].name);
            if (item == NULL) {
                if (PyErr_Occurred()) {
                    return -1;
                }
                if (!fields[i].has_default) {
                    return 0;
                }
                continue;
            }
            int ok = dcast_validate_spec(item, fields[i].spec, strict);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }

    int is_mapping = PyObject_IsInstance(value, DcastMappingABC);
    if (is_mapping < 0) {
        return -1;
    }
    if (is_mapping) {
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = PyObject_GetItem(value, fields[i].name);
            if (item == NULL) {
                if (PyErr_ExceptionMatches(PyExc_KeyError)) {
                    PyErr_Clear();
                    if (!fields[i].has_default) {
                        return 0;
                    }
                    continue;
                }
                return -1;
            }
            int ok = dcast_validate_spec(item, fields[i].spec, strict);
            Py_DECREF(item);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }

    if (!strict && (PyList_Check(value) || PyTuple_Check(value))) {
        int is_list = PyList_Check(value);
        Py_ssize_t seq_len = is_list ? PyList_Size(value) : PyTuple_Size(value);
        Py_ssize_t pos_idx = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            if (fields[i].kw_only) {
                if (!fields[i].has_default) {
                    return 0;
                }
                continue;
            }
            if (pos_idx < seq_len) {
                PyObject *item = is_list ? PyList_GetItem(value, pos_idx)
                                         : PyTuple_GetItem(value, pos_idx);
                if (item == NULL) {
                    return -1;
                }
                int ok = dcast_validate_spec(item, fields[i].spec, strict);
                if (ok <= 0) {
                    return ok;
                }
                pos_idx++;
            } else if (!fields[i].has_default) {
                return 0;
            }
        }
        if (pos_idx < seq_len) {
            return 0;
        }
        return 1;
    }

    return 0;
}

int
dcast_validate_spec(PyObject *value, const DcastSpec *spec, int strict)
{
    if (Py_EnterRecursiveCall(" while validating value")) {
        return -1;
    }

    int result = 0;
    switch (spec->kind) {
        case SPEC_ANY:
            result = 1;
            break;
        case SPEC_NONE:
            result = (value == Py_None);
            break;
        case SPEC_BOOL:
            result = validate_bool(value, strict);
            break;
        case SPEC_INT:
            result = validate_int(value, strict);
            break;
        case SPEC_FLOAT:
            result = validate_float(value, strict);
            break;
        case SPEC_STR:
            result = validate_str(value, strict);
            break;
        case SPEC_BYTES:
            result = validate_bytes(value, strict);
            break;
        case SPEC_BYTEARRAY:
            result = validate_bytearray(value, strict);
            break;
        case SPEC_COMPLEX:
            result = validate_complex(value, strict);
            break;
        case SPEC_LIST:
            result = validate_list(value, spec, strict);
            break;
        case SPEC_TUPLE_VAR:
            result = validate_tuple_var(value, spec, strict);
            break;
        case SPEC_TUPLE_FIXED:
            result = validate_tuple_fixed(value, spec, strict);
            break;
        case SPEC_SET:
            result = validate_set_like(value, spec->data.set.item, 0, strict);
            break;
        case SPEC_FROZENSET:
            result = validate_set_like(value, spec->data.frozenset.item, 1, strict);
            break;
        case SPEC_DICT:
            result = validate_dict(value, spec, strict);
            break;
        case SPEC_UNION:
            result = validate_union(value, spec, strict);
            break;
        case SPEC_DATACLASS:
            result = validate_dataclass(value, spec, strict);
            break;
    }

    Py_LeaveRecursiveCall();
    return result;
}

PyObject *
dcast_py_validate(PyObject *self, PyObject *args, PyObject *kwargs)
{
    (void)self;
    static char *kwlist[] = {"value", "target", "strict", NULL};
    PyObject *value = NULL;
    PyObject *target = NULL;
    int strict = 1;

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OO|p:validate", kwlist, &value, &target, &strict)) {
        return NULL;
    }

    DcastSpec *spec = dcast_resolve_spec(target);
    if (spec == NULL) {
        return NULL;
    }

    int ok = dcast_validate_spec(value, spec, strict);
    Py_DECREF(spec);
    if (ok < 0) {
        return NULL;
    }
    return PyBool_FromLong(ok);
}
