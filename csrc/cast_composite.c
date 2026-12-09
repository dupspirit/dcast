#include "cast_internal.h"
#include "validate.h"

#include <stddef.h>

PyObject *
dcast_cast_union(PyObject *obj, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    Py_ssize_t count = spec->data.union_.count;
    DcastSpec **items = spec->data.union_.items;

    /* Pass 1: try exact match (Rule.NONE) first without allocating. */
    for (Py_ssize_t i = 0; i < count; i++) {
        int ok = dcast_validate_spec(obj, items[i], DCAST_RULES_NONE);
        if (ok < 0) {
            return NULL;
        }
        if (ok) {
            Py_INCREF(obj);
            return obj;
        }
    }

    /* Pass 2: if coercion rules are enabled, try declared order with rules. */
    if (!dcast_rules_is_none(rules)) {
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *res = dcast_cast_spec(obj, items[i], rules, NULL);
            if (res != NULL) {
                return res;
            }
            if (PyErr_Occurred()) {
                return NULL;
            }
        }
    }

    dcast_err_set_spec(err, spec, obj);
    return NULL;
}

/* Both field structs start with PyObject *name, enabling a single extra-key checker. */
typedef char dcast_assert_field_name_offset[
    (offsetof(DcastField, name) == 0 && offsetof(DcastTypedDictField, name) == 0) ? 1 : -1
];

static int
key_in_fields(PyObject *key, const void *fields, size_t stride, Py_ssize_t count)
{
    const char *base = (const char *)fields;
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *name = *(PyObject * const *)(base + (size_t)i * stride);
        int eq = PyObject_RichCompareBool(key, name, Py_EQ);
        if (eq != 0) {
            return eq;
        }
    }
    return 0;
}

/* Returns 1 if no extra keys, 0 if extra key found (error set), -1 on Python exception. */
static int
check_extra_keys(PyObject *mapping, int is_dict,
                 const void *fields, size_t stride, Py_ssize_t count,
                 DcastError *err)
{
    if (is_dict) {
        PyObject *k = NULL;
        PyObject *v = NULL;
        Py_ssize_t pos = 0;
        while (PyDict_Next(mapping, &pos, &k, &v)) {
            Py_INCREF(k);
            int found = key_in_fields(k, fields, stride, count);
            if (found < 0) {
                Py_DECREF(k);
                return -1;
            }
            if (!found) {
                dcast_err_set_msg(err, "Unexpected key %R", k);
                Py_DECREF(k);
                return 0;
            }
            Py_DECREF(k);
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
        int found = key_in_fields(k, fields, stride, count);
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

/* Lookup key in a dict or generic Mapping.
 * Returns 1 with new ref in *out_val, 0 if missing, -1 on Python exception. */
static int
mapping_get_item(PyObject *mapping, int is_dict, PyObject *key, PyObject **out_val)
{
    if (is_dict) {
        PyObject *item = PyDict_GetItemWithError(mapping, key);
        if (item == NULL) {
            return PyErr_Occurred() ? -1 : 0;
        }
        Py_INCREF(item);
        *out_val = item;
        return 1;
    }
    PyObject *item = PyObject_GetItem(mapping, key);
    if (item == NULL) {
        if (PyErr_ExceptionMatches(PyExc_KeyError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    *out_val = item;
    return 1;
}

static PyObject *
cast_record_from_container(PyObject *obj, PyObject *cls,
                           const DcastField *fields, Py_ssize_t count,
                           const DcastSpec *spec, DcastRules rules,
                           DcastRules map_rule, DcastRules seq_rule,
                           DcastRules iter_rule, DcastError *err)
{
    if (dcast_rules_any(rules, map_rule)) {
        int is_dict = PyDict_Check(obj);
        int is_mapping = is_dict;
        if (!is_dict) {
            is_mapping = PyObject_IsInstance(obj, DcastMappingABC);
            if (is_mapping < 0) {
                return NULL;
            }
        }
        if (is_mapping) {
            if (!dcast_rules_any(rules, DCAST_R_IGNORE_EXTRA_KEYS)) {
                int ok = check_extra_keys(obj, is_dict, fields, sizeof(*fields), count, err);
                if (ok <= 0) {
                    return NULL;
                }
            }
            PyObject *kwargs = PyDict_New();
            if (kwargs == NULL) {
                return NULL;
            }
            for (Py_ssize_t i = 0; i < count; i++) {
                PyObject *item = NULL;
                int found = mapping_get_item(obj, is_dict, fields[i].name, &item);
                if (found < 0) {
                    Py_DECREF(kwargs);
                    return NULL;
                }
                if (found == 0) {
                    if (!fields[i].has_default) {
                        Py_DECREF(kwargs);
                        dcast_err_set_msg(err,
                                          "Missing required field %R", fields[i].name);
                        return NULL;
                    }
                    continue;
                }
                PyObject *casted = dcast_cast_spec(item, fields[i].spec, rules, err);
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
            PyObject *res = dcast_call_kwargs(cls, kwargs);
            Py_DECREF(kwargs);
            return res;
        }
    }

    if (dcast_rules_any(rules, dcast_rules_or(seq_rule, iter_rule)) &&
        (PyList_Check(obj) || PyTuple_Check(obj))) {
        int is_list = PyList_Check(obj);
        Py_ssize_t seq_len = is_list ? PyList_Size(obj) : PyTuple_Size(obj);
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
                PyObject *item = is_list ? PyList_GetItem(obj, pos_idx)
                                         : PyTuple_GetItem(obj, pos_idx);
                if (item == NULL) {
                    Py_DECREF(kwargs);
                    return NULL;
                }
                Py_INCREF(item);
                PyObject *casted = dcast_cast_spec(item, fields[i].spec, rules, err);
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
        PyObject *res = dcast_call_kwargs(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    if (dcast_rules_any(rules, iter_rule)) {
        PyObject *iter = dcast_get_generic_iter(obj);
        if (iter == NULL) {
            if (PyErr_Occurred()) {
                return NULL;
            }
            dcast_err_set_spec(err, spec, obj);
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
            PyObject *casted = dcast_cast_spec(item, fields[i].spec, rules, err);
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
        PyObject *res = dcast_call_kwargs(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    dcast_err_set_spec(err, spec, obj);
    return NULL;
}

PyObject *
dcast_cast_dataclass(PyObject *obj, const DcastSpec *spec,
               DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.dataclass.cls;
    const DcastField *fields = spec->data.dataclass.fields;
    Py_ssize_t count = spec->data.dataclass.count;

    int is_inst = PyObject_IsInstance(obj, cls);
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
            PyObject *attr = PyObject_GetAttr(obj, fields[i].name);
            if (attr == NULL) {
                Py_DECREF(kwargs);
                if (PyErr_ExceptionMatches(PyExc_AttributeError)) {
                    PyErr_Clear();
                    dcast_err_set_msg(err, "Missing field %R", fields[i].name);
                }
                return NULL;
            }
            PyObject *casted = dcast_cast_spec(attr, fields[i].spec, rules, err);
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
            Py_INCREF(obj);
            return obj;
        }
        PyObject *res = dcast_call_kwargs(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    return cast_record_from_container(
        obj, cls, fields, count, spec, rules,
        DCAST_R_MAP_TO_DATACLASS, DCAST_R_SEQ_TO_DATACLASS,
        DCAST_R_ITER_TO_DATACLASS, err);
}

PyObject *
dcast_cast_literal(PyObject *obj, const DcastSpec *spec, DcastError *err)
{
    int ok = dcast_literal_matches(obj, spec);
    if (ok < 0) {
        return NULL;
    }
    if (ok) {
        Py_INCREF(obj);
        return obj;
    }
    dcast_err_set_spec(err, spec, obj);
    return NULL;
}

PyObject *
dcast_cast_enum(PyObject *obj, const DcastSpec *spec, DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.enum_.cls;

    int is_inst = PyObject_IsInstance(obj, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        Py_INCREF(obj);
        return obj;
    }

    if (dcast_rules_any(rules, DCAST_R_VALUE_TO_ENUM)) {
        PyObject *lookup = obj;
        PyObject *coerced = NULL;
        if (spec->data.enum_.value_spec != NULL) {
            coerced = dcast_cast_spec(
                obj, spec->data.enum_.value_spec, rules, NULL);
            if (coerced == NULL) {
                if (PyErr_Occurred()) {
                    return NULL;
                }
                lookup = NULL;
            } else {
                lookup = coerced;
            }
        }
        if (lookup != NULL) {
            PyObject *res = PyObject_CallFunctionObjArgs(cls, lookup, NULL);
            Py_XDECREF(coerced);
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
    }

    if (dcast_rules_any(rules, DCAST_R_NAME_TO_ENUM) && PyUnicode_Check(obj)) {
        PyObject *res = PyObject_GetItem(cls, obj);
        if (res != NULL) {
            return res;
        }
        if (PyErr_ExceptionMatches(PyExc_KeyError)) {
            PyErr_Clear();
        } else {
            return NULL;
        }
    }

    dcast_err_set_spec(err, spec, obj);
    return NULL;
}

static PyObject *
cast_typeddict_from_mapping(PyObject *mapping, int is_dict, const DcastSpec *spec,
                            DcastRules rules, DcastError *err, int allow_reuse)
{
    const DcastTypedDictField *fields = spec->data.typeddict.fields;
    Py_ssize_t count = spec->data.typeddict.count;

    if (!dcast_rules_any(rules, DCAST_R_IGNORE_EXTRA_KEYS)) {
        int ok = check_extra_keys(mapping, is_dict, fields, sizeof(*fields), count, err);
        if (ok <= 0) {
            return NULL;
        }
    }

    PyObject *out = PyDict_New();
    if (out == NULL) {
        return NULL;
    }
    int changed = 0;
    for (Py_ssize_t i = 0; i < count; i++) {
        PyObject *item = NULL;
        int found = mapping_get_item(mapping, is_dict, fields[i].name, &item);
        if (found < 0) {
            Py_DECREF(out);
            return NULL;
        }
        if (found == 0) {
            if (fields[i].required) {
                Py_DECREF(out);
                dcast_err_set_msg(err, "Missing required key %R", fields[i].name);
                return NULL;
            }
            continue;
        }
        PyObject *casted = dcast_cast_spec(item, fields[i].spec, rules, err);
        if (casted == NULL) {
            Py_DECREF(item);
            dcast_err_push_key(err, fields[i].name);
            Py_DECREF(out);
            return NULL;
        }
        if (casted != item) {
            changed = 1;
        }
        Py_DECREF(item);
        if (PyDict_SetItem(out, fields[i].name, casted) < 0) {
            Py_DECREF(casted);
            Py_DECREF(out);
            return NULL;
        }
        Py_DECREF(casted);
    }
    if (allow_reuse && is_dict && !changed && PyDict_Size(mapping) == PyDict_Size(out)) {
        Py_DECREF(out);
        Py_INCREF(mapping);
        return mapping;
    }
    return out;
}

PyObject *
dcast_cast_typeddict(PyObject *obj, const DcastSpec *spec,
               DcastRules rules, DcastError *err)
{
    if (PyDict_Check(obj)) {
        return cast_typeddict_from_mapping(obj, 1, spec, rules, err, 1);
    }

    if (dcast_rules_any(rules, DCAST_R_MAP_TO_DICT)) {
        int is_mapping = PyObject_IsInstance(obj, DcastMappingABC);
        if (is_mapping < 0) {
            return NULL;
        }
        if (is_mapping) {
            return cast_typeddict_from_mapping(obj, 0, spec, rules, err, 0);
        }
    }

    PyObject *record = NULL;
    int rec_rc = dcast_extract_record_dict(obj, rules, err, &record);
    if (rec_rc < 0) {
        return NULL;
    }
    if (rec_rc > 0) {
        PyObject *out = cast_typeddict_from_mapping(record, 1, spec, rules, err, 0);
        Py_DECREF(record);
        return out;
    }

    if (dcast_rules_any(rules, DCAST_R_ITER_TO_DICT)) {
        PyObject *iter = dcast_get_generic_iter(obj);
        if (iter == NULL) {
            if (PyErr_Occurred()) {
                return NULL;
            }
            dcast_err_set_spec(err, spec, obj);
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
            Py_INCREF(k);
            Py_INCREF(v);
            if (PyDict_SetItem(tmp, k, v) < 0) {
                int is_unhashable = PyErr_ExceptionMatches(PyExc_TypeError);
                if (is_unhashable) {
                    PyErr_Clear();
                    dcast_err_set_type(err, "hashable key", k);
                    dcast_err_push_dict_key(err, k);
                }
                Py_DECREF(k);
                Py_DECREF(v);
                Py_DECREF(pair);
                Py_DECREF(iter);
                Py_DECREF(tmp);
                return NULL;
            }
            Py_DECREF(k);
            Py_DECREF(v);
            Py_DECREF(pair);
            idx++;
        }
        Py_DECREF(iter);
        if (PyErr_Occurred()) {
            Py_DECREF(tmp);
            return NULL;
        }
        PyObject *out = cast_typeddict_from_mapping(tmp, 1, spec, rules, err, 0);
        Py_DECREF(tmp);
        return out;
    }

    dcast_err_set_spec(err, spec, obj);
    return NULL;
}

PyObject *
dcast_cast_namedtuple(PyObject *obj, const DcastSpec *spec,
                DcastRules rules, DcastError *err)
{
    PyObject *cls = spec->data.namedtuple.cls;
    const DcastField *fields = spec->data.namedtuple.fields;
    Py_ssize_t count = spec->data.namedtuple.count;

    int is_inst = PyObject_IsInstance(obj, cls);
    if (is_inst < 0) {
        return NULL;
    }
    if (is_inst) {
        if (!PyTuple_Check(obj) || PyTuple_Size(obj) != count) {
            dcast_err_set_spec(err, spec, obj);
            return NULL;
        }
        PyObject *kwargs = PyDict_New();
        if (kwargs == NULL) {
            return NULL;
        }
        int changed = 0;
        for (Py_ssize_t i = 0; i < count; i++) {
            PyObject *item = PyTuple_GetItem(obj, i);
            if (item == NULL) {
                Py_DECREF(kwargs);
                return NULL;
            }
            PyObject *casted = dcast_cast_spec(item, fields[i].spec, rules, err);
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
            Py_INCREF(obj);
            return obj;
        }
        PyObject *res = dcast_call_kwargs(cls, kwargs);
        Py_DECREF(kwargs);
        return res;
    }

    return cast_record_from_container(
        obj, cls, fields, count, spec, rules,
        DCAST_R_MAP_TO_NAMEDTUPLE, DCAST_R_SEQ_TO_NAMEDTUPLE,
        DCAST_R_ITER_TO_NAMEDTUPLE, err);
}
