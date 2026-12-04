#include "rules.h"

typedef struct {
    const char *name;
    DcastRules mask;
} DcastRuleEntry;

static const DcastRuleEntry g_rule_table[] = {
#define DCAST_RULE_ENTRY(name) {#name, (1ULL << DCAST_BIT_##name)},
    DCAST_RULE_LIST(DCAST_RULE_ENTRY)
#undef DCAST_RULE_ENTRY
};

static const DcastRuleEntry g_preset_table[] = {
    {"NONE", DCAST_RULES_NONE},
    {"BASIC", DCAST_RULES_BASIC},
    {"EXTENDED", DCAST_RULES_EXTENDED},
    {"UNSAFE", DCAST_RULES_UNSAFE},
    {"ALL", DCAST_RULES_ALL},
};

static PyObject *g_rule_type = NULL;

static int
parse_single_rule_int(PyObject *obj, DcastRules *out)
{
    if (obj == Py_True || obj == Py_False) {
        PyErr_SetString(PyExc_TypeError,
                        "rules must be a Rule, int bitmask, or iterable of Rules, not bool");
        return -1;
    }
    if (!PyLong_Check(obj)) {
        PyObject *type_name = PyObject_GetAttrString((PyObject *)Py_TYPE(obj), "__name__");
        if (type_name != NULL) {
            PyErr_Format(PyExc_TypeError,
                         "rule flag must be a Rule or int, got %S", type_name);
            Py_DECREF(type_name);
        } else {
            PyErr_Clear();
            PyErr_SetString(PyExc_TypeError, "rule flag must be a Rule or int");
        }
        return -1;
    }
    unsigned long long val = PyLong_AsUnsignedLongLong(obj);
    if (val == (unsigned long long)-1 && PyErr_Occurred()) {
        if (PyErr_ExceptionMatches(PyExc_OverflowError)) {
            PyErr_Clear();
            PyErr_SetString(PyExc_ValueError, "Invalid rules bitmask: out of range");
        }
        return -1;
    }
    if ((val & ~DCAST_RULES_ALL) != 0ULL) {
        PyErr_Format(PyExc_ValueError,
                     "Unknown rule bit(s) in mask: 0x%llx", val);
        return -1;
    }
    *out = (DcastRules)val;
    return 0;
}

int
dcast_parse_rules(PyObject *obj, DcastRules *out)
{
    if (obj == Py_True || obj == Py_False) {
        PyErr_SetString(PyExc_TypeError,
                        "rules must be a Rule, int bitmask, or iterable of Rules, not bool");
        return -1;
    }
    if (PyLong_Check(obj)) {
        return parse_single_rule_int(obj, out);
    }
    if (PyUnicode_Check(obj) || PyBytes_Check(obj) || PyByteArray_Check(obj)) {
        PyErr_SetString(PyExc_TypeError,
                        "rules must be a Rule, int bitmask, or iterable of Rules");
        return -1;
    }

    PyObject *iter = PyObject_GetIter(obj);
    if (iter == NULL) {
        if (PyErr_ExceptionMatches(PyExc_TypeError)) {
            PyErr_Clear();
            PyErr_SetString(PyExc_TypeError,
                            "rules must be a Rule, int bitmask, or iterable of Rules");
        }
        return -1;
    }

    DcastRules combined = DCAST_RULES_NONE;
    PyObject *item = NULL;
    while ((item = PyIter_Next(iter)) != NULL) {
        DcastRules flag = 0;
        int rc = parse_single_rule_int(item, &flag);
        Py_DECREF(item);
        if (rc < 0) {
            Py_DECREF(iter);
            return -1;
        }
        combined |= flag;
    }
    Py_DECREF(iter);
    if (PyErr_Occurred()) {
        return -1;
    }

    *out = combined;
    return 0;
}

PyObject *
dcast_rules_to_py(DcastRules rules)
{
    PyObject *raw = PyLong_FromUnsignedLongLong(rules);
    if (raw == NULL) {
        return NULL;
    }
    if (g_rule_type == NULL) {
        return raw;
    }
    PyObject *wrapped = PyObject_CallFunctionObjArgs(g_rule_type, raw, NULL);
    Py_DECREF(raw);
    return wrapped;
}

PyObject *
dcast_rules_to_names(DcastRules rules)
{
    Py_ssize_t count = 0;
    for (Py_ssize_t i = 0; i < DCAST_RULE_COUNT; i++) {
        if (rules & g_rule_table[i].mask) {
            count++;
        }
    }

    PyObject *tuple = PyTuple_New(count);
    if (tuple == NULL) {
        return NULL;
    }

    Py_ssize_t idx = 0;
    for (Py_ssize_t i = 0; i < DCAST_RULE_COUNT; i++) {
        if (rules & g_rule_table[i].mask) {
            PyObject *name = PyUnicode_FromString(g_rule_table[i].name);
            if (name == NULL) {
                Py_DECREF(tuple);
                return NULL;
            }
            PyTuple_SetItem(tuple, idx++, name);
        }
    }
    return tuple;
}

PyObject *
dcast_rules_format_repr(DcastRules rules)
{
    Py_ssize_t num_presets = (Py_ssize_t)(sizeof(g_preset_table) / sizeof(g_preset_table[0]));
    for (Py_ssize_t i = 0; i < num_presets; i++) {
        if (rules == g_preset_table[i].mask) {
            return PyUnicode_FromFormat("Rule.%s", g_preset_table[i].name);
        }
    }

    PyObject *parts = PyList_New(0);
    if (parts == NULL) {
        return NULL;
    }

    /* Greedily factor out additive presets (largest first) before individual bits. */
    static const DcastRuleEntry decompose_presets[] = {
        {"EXTENDED", DCAST_RULES_EXTENDED},
        {"BASIC", DCAST_RULES_BASIC},
        {"UNSAFE", DCAST_RULES_UNSAFE},
    };
    DcastRules remaining = rules;
    Py_ssize_t num_decomp = (Py_ssize_t)(sizeof(decompose_presets) / sizeof(decompose_presets[0]));
    for (Py_ssize_t i = 0; i < num_decomp; i++) {
        DcastRules mask = decompose_presets[i].mask;
        if ((remaining & mask) == mask) {
            PyObject *part = PyUnicode_FromFormat("Rule.%s", decompose_presets[i].name);
            if (part == NULL) {
                Py_DECREF(parts);
                return NULL;
            }
            if (PyList_Append(parts, part) < 0) {
                Py_DECREF(part);
                Py_DECREF(parts);
                return NULL;
            }
            Py_DECREF(part);
            remaining &= ~mask;
        }
    }

    for (Py_ssize_t i = 0; i < DCAST_RULE_COUNT; i++) {
        if (remaining & g_rule_table[i].mask) {
            PyObject *part = PyUnicode_FromFormat("Rule.%s", g_rule_table[i].name);
            if (part == NULL) {
                Py_DECREF(parts);
                return NULL;
            }
            if (PyList_Append(parts, part) < 0) {
                Py_DECREF(part);
                Py_DECREF(parts);
                return NULL;
            }
            Py_DECREF(part);
        }
    }

    PyObject *sep = PyUnicode_FromString(" | ");
    if (sep == NULL) {
        Py_DECREF(parts);
        return NULL;
    }
    PyObject *joined = PyUnicode_Join(sep, parts);
    Py_DECREF(sep);
    Py_DECREF(parts);
    return joined;
}

PyObject *
dcast_py_set_rule_type(PyObject *self, PyObject *arg)
{
    (void)self;
    if (!PyCallable_Check(arg)) {
        PyErr_SetString(PyExc_TypeError, "rule_type must be callable");
        return NULL;
    }
    Py_XINCREF(arg);
    Py_XDECREF(g_rule_type);
    g_rule_type = arg;
    Py_RETURN_NONE;
}

int
dcast_rules_init(PyObject *module)
{
    PyObject *defs = PyDict_New();
    if (defs == NULL) {
        return -1;
    }

    for (Py_ssize_t i = 0; i < DCAST_RULE_COUNT; i++) {
        PyObject *val = PyLong_FromUnsignedLongLong(g_rule_table[i].mask);
        if (val == NULL) {
            Py_DECREF(defs);
            return -1;
        }
        if (PyDict_SetItemString(defs, g_rule_table[i].name, val) < 0) {
            Py_DECREF(val);
            Py_DECREF(defs);
            return -1;
        }
        Py_DECREF(val);
    }

    Py_ssize_t num_presets = (Py_ssize_t)(sizeof(g_preset_table) / sizeof(g_preset_table[0]));
    for (Py_ssize_t i = 0; i < num_presets; i++) {
        PyObject *val = PyLong_FromUnsignedLongLong(g_preset_table[i].mask);
        if (val == NULL) {
            Py_DECREF(defs);
            return -1;
        }
        if (PyDict_SetItemString(defs, g_preset_table[i].name, val) < 0) {
            Py_DECREF(val);
            Py_DECREF(defs);
            return -1;
        }
        Py_DECREF(val);
    }

    if (PyModule_AddObject(module, "_RULE_DEFS", defs) < 0) {
        Py_DECREF(defs);
        return -1;
    }
    return 0;
}
