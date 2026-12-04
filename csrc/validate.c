#include "validate.h"

#include "datacast.h"

static int validate_strict(PyObject *value, const DcastSpec *spec);

static int
validate_list(PyObject *value, const DcastSpec *spec)
{
    if (!PyList_Check(value)) {
        return 0;
    }
    const DcastSpec *item_spec = spec->data.list.item;
    if (item_spec->kind == SPEC_ANY) {
        return 1;
    }
    Py_ssize_t n = PyList_Size(value);
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject *item = PyList_GetItem(value, i);
        if (item == NULL) {
            return -1;
        }
        int ok = validate_strict(item, item_spec);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_tuple_var(PyObject *value, const DcastSpec *spec)
{
    if (!PyTuple_Check(value)) {
        return 0;
    }
    const DcastSpec *item_spec = spec->data.tuple_var.item;
    if (item_spec->kind == SPEC_ANY) {
        return 1;
    }
    Py_ssize_t n = PyTuple_Size(value);
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject *item = PyTuple_GetItem(value, i);
        if (item == NULL) {
            return -1;
        }
        int ok = validate_strict(item, item_spec);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_tuple_fixed(PyObject *value, const DcastSpec *spec)
{
    if (!PyTuple_Check(value)) {
        return 0;
    }
    Py_ssize_t count = spec->data.tuple_fixed.count;
    if (PyTuple_Size(value) != count) {
        return 0;
    }
    DcastSpec **items = spec->data.tuple_fixed.items;
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = PyTuple_GetItem(value, i);
        if (item == NULL) {
            return -1;
        }
        int ok = validate_strict(item, items[i]);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_set_like(PyObject *value, const DcastSpec *item_spec, int is_frozen)
{
    int exact = is_frozen ? PyFrozenSet_Check(value) : PySet_Check(value);
    if (!exact) {
        return 0;
    }
    if (item_spec->kind == SPEC_ANY) {
        return 1;
    }

    PyObject *iter = PyObject_GetIter(value);
    if (iter == NULL) {
        return -1;
    }
    PyObject *item = NULL;
    while ((item = PyIter_Next(iter)) != NULL) {
        int ok = validate_strict(item, item_spec);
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
validate_dict(PyObject *value, const DcastSpec *spec)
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
        int ok = validate_strict(k, key_spec);
        if (ok <= 0) {
            return ok;
        }
        ok = validate_strict(v, val_spec);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_union(PyObject *value, const DcastSpec *spec)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;
    for (Py_ssize_t i = 0; i < count; i++) {
        int ok = validate_strict(value, items[i]);
        if (ok != 0) {
            return ok;
        }
    }
    return 0;
}

static int
validate_dataclass(PyObject *value, const DcastSpec *spec)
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
            int ok = validate_strict(attr, fields[i].spec);
            Py_DECREF(attr);
            if (ok <= 0) {
                return ok;
            }
        }
        return 1;
    }

    return 0;
}

int
dcast_literal_matches(PyObject *value, const DcastSpec *spec)
{
    Py_ssize_t count = spec->data.literal.count;
    PyObject **values = spec->data.literal.values;
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *choice = values[i];
        if (Py_TYPE(value) != Py_TYPE(choice)) {
            continue;
        }
        if (value == choice) {
            return 1;
        }
        int eq = PyObject_RichCompareBool(value, choice, Py_EQ);
        if (eq != 0) {
            return eq;
        }
    }
    return 0;
}

static int
validate_typeddict(PyObject *value, const DcastSpec *spec)
{
    if (!PyDict_Check(value)) {
        return 0;
    }
    const DcastTypedDictField *fields = spec->data.typeddict.fields;
    Py_ssize_t count = spec->data.typeddict.count;

    /* First precedence: reject unexpected keys in strict mode (IGNORE_EXTRA_KEYS off). */
    PyObject *k = NULL;
    PyObject *v = NULL;
    Py_ssize_t pos = 0;
    while (PyDict_Next(value, &pos, &k, &v)) {
        int found = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            int eq = PyObject_RichCompareBool(k, fields[i].name, Py_EQ);
            if (eq < 0) {
                return -1;
            }
            if (eq) {
                found = 1;
                break;
            }
        }
        if (!found) {
            return 0;
        }
    }

    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = PyDict_GetItemWithError(value, fields[i].name);
        if (item == NULL) {
            if (PyErr_Occurred()) {
                return -1;
            }
            if (fields[i].required) {
                return 0;
            }
            continue;
        }
        int ok = validate_strict(item, fields[i].spec);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_namedtuple(PyObject *value, const DcastSpec *spec)
{
    PyObject *cls = spec->data.namedtuple.cls;
    const DcastField *fields = spec->data.namedtuple.fields;
    Py_ssize_t count = spec->data.namedtuple.count;

    int is_inst = PyObject_IsInstance(value, cls);
    if (is_inst <= 0) {
        return is_inst;
    }
    if (!PyTuple_Check(value) || PyTuple_Size(value) != count) {
        return 0;
    }
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = PyTuple_GetItem(value, i);
        if (item == NULL) {
            return -1;
        }
        int ok = validate_strict(item, fields[i].spec);
        if (ok <= 0) {
            return ok;
        }
    }
    return 1;
}

static int
validate_strict(PyObject *value, const DcastSpec *spec)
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
            result = dcast_is_bool(value);
            break;
        case SPEC_INT:
            result = PyLong_Check(value) && !dcast_is_bool(value);
            break;
        case SPEC_FLOAT:
            result = PyFloat_Check(value);
            break;
        case SPEC_STR:
            result = PyUnicode_Check(value);
            break;
        case SPEC_BYTES:
            result = PyBytes_Check(value);
            break;
        case SPEC_BYTEARRAY:
            result = PyByteArray_Check(value);
            break;
        case SPEC_COMPLEX:
            result = PyComplex_Check(value);
            break;
        case SPEC_LIST:
            result = validate_list(value, spec);
            break;
        case SPEC_TUPLE_VAR:
            result = validate_tuple_var(value, spec);
            break;
        case SPEC_TUPLE_FIXED:
            result = validate_tuple_fixed(value, spec);
            break;
        case SPEC_SET:
            result = validate_set_like(value, spec->data.set.item, 0);
            break;
        case SPEC_FROZENSET:
            result = validate_set_like(value, spec->data.frozenset.item, 1);
            break;
        case SPEC_DICT:
            result = validate_dict(value, spec);
            break;
        case SPEC_UNION:
            result = validate_union(value, spec);
            break;
        case SPEC_DATACLASS:
            result = validate_dataclass(value, spec);
            break;
        case SPEC_LITERAL:
            result = dcast_literal_matches(value, spec);
            break;
        case SPEC_ENUM:
            result = PyObject_IsInstance(value, spec->data.enum_.cls);
            break;
        case SPEC_TYPEDDICT:
            result = validate_typeddict(value, spec);
            break;
        case SPEC_NAMEDTUPLE:
            result = validate_namedtuple(value, spec);
            break;
        case SPEC_DECIMAL:
        case SPEC_UUID:
        case SPEC_PATH:
        case SPEC_DATETIME:
        case SPEC_TIME:
        case SPEC_TIMEDELTA:
            result = PyObject_IsInstance(value, spec->data.stdlib.cls);
            break;
        case SPEC_DATE: {
            int is_date = PyObject_IsInstance(value, spec->data.stdlib.cls);
            if (is_date <= 0) {
                result = is_date;
            } else {
                int is_dt = PyObject_IsInstance(value, spec->data.stdlib.aux1);
                result = (is_dt < 0) ? -1 : !is_dt;
            }
            break;
        }
    }

    Py_LeaveRecursiveCall();
    return result;
}

int
dcast_validate_spec(PyObject *value, const DcastSpec *spec, DcastRules rules)
{
    if (dcast_rules_is_none(rules)) {
        return validate_strict(value, spec);
    }

    PyObject *casted = dcast_datacast_spec(value, spec, rules, NULL);
    if (casted != NULL) {
        Py_DECREF(casted);
        return 1;
    }
    if (PyErr_Occurred()) {
        return -1;
    }
    return 0;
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
            args, kwargs, "OO|$p:validate", kwlist, &value, &target, &strict)) {
        return NULL;
    }

    DcastSpec *spec = dcast_resolve_spec(target);
    if (spec == NULL) {
        return NULL;
    }

    DcastRules rules = strict ? DCAST_RULES_NONE : DCAST_RULES_BASIC;
    int ok = dcast_validate_spec(value, spec, rules);
    Py_DECREF(spec);
    if (ok < 0) {
        return NULL;
    }
    return PyBool_FromLong(ok);
}
