#include "caster.h"

#include "cast.h"
#include "spec.h"
#include "validate.h"

PyObject *DcastCaster_Type = NULL;

static PyObject *
caster_new(PyTypeObject *type, PyObject *args, PyObject *kwargs)
{
    static char *kwlist[] = {"rules", NULL};
    PyObject *rules_obj = NULL;

    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|O:Caster", kwlist, &rules_obj)) {
        return NULL;
    }

    DcastRules rules = DCAST_RULES_BASIC;
    if (rules_obj != NULL) {
        if (dcast_parse_rules(rules_obj, &rules) < 0) {
            return NULL;
        }
    }

    allocfunc alloc_fn = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    DcastCaster *self = (DcastCaster *)alloc_fn(type, 0);
    if (self == NULL) {
        return NULL;
    }
    self->rules = rules;
    return (PyObject *)self;
}

static void
caster_dealloc(PyObject *obj)
{
    PyTypeObject *tp = Py_TYPE(obj);
    freefunc free_fn = (freefunc)PyType_GetSlot(tp, Py_tp_free);
    free_fn(obj);
    Py_DECREF(tp);
}

static PyObject *
caster_repr(PyObject *obj)
{
    DcastCaster *self = (DcastCaster *)obj;
    PyObject *rules_str = dcast_rules_format_repr(self->rules);
    if (rules_str == NULL) {
        return NULL;
    }
    PyObject *res = PyUnicode_FromFormat("Caster(%U)", rules_str);
    Py_DECREF(rules_str);
    return res;
}

static PyObject *
caster_richcompare(PyObject *self_obj, PyObject *other, int op)
{
    if (!PyObject_TypeCheck(other, (PyTypeObject *)DcastCaster_Type) ||
        (op != Py_EQ && op != Py_NE)) {
        Py_RETURN_NOTIMPLEMENTED;
    }
    DcastCaster *a = (DcastCaster *)self_obj;
    DcastCaster *b = (DcastCaster *)other;
    int eq = (a->rules.lo == b->rules.lo && a->rules.hi == b->rules.hi);
    return PyBool_FromLong(op == Py_EQ ? eq : !eq);
}

static Py_hash_t
caster_hash(PyObject *obj)
{
    DcastCaster *self = (DcastCaster *)obj;
    uint64_t h = self->rules.lo ^ (self->rules.hi * 0x9e3779b97f4a7c15ULL);
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    Py_hash_t res = (Py_hash_t)h;
    return res == -1 ? -2 : res;
}

static PyObject *
caster_get_rules(PyObject *obj, void *closure)
{
    (void)closure;
    DcastCaster *self = (DcastCaster *)obj;
    return dcast_rules_to_py(self->rules);
}

static PyObject *
caster_get_rule_names(PyObject *obj, void *closure)
{
    (void)closure;
    DcastCaster *self = (DcastCaster *)obj;
    return dcast_rules_to_names(self->rules);
}

static PyObject *
caster_validate(PyObject *self_obj, PyObject *args, PyObject *kwargs)
{
    DcastCaster *self = (DcastCaster *)self_obj;
    static char *kwlist[] = {"obj", "typ", NULL};
    PyObject *obj = NULL;
    PyObject *typ = NULL;

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OO:validate", kwlist, &obj, &typ)) {
        return NULL;
    }

    DcastSpec *spec = dcast_resolve_spec(typ);
    if (spec == NULL) {
        return NULL;
    }

    int ok = dcast_validate_spec(obj, spec, self->rules);
    Py_DECREF(spec);
    if (ok < 0) {
        return NULL;
    }
    return PyBool_FromLong(ok);
}

static PyObject *
caster_cast(PyObject *self_obj, PyObject *args, PyObject *kwargs)
{
    DcastCaster *self = (DcastCaster *)self_obj;
    static char *kwlist[] = {"obj", "typ", "default", NULL};
    PyObject *obj = NULL;
    PyObject *typ = NULL;
    PyObject *default_val = NULL;

    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OO|$O:cast", kwlist, &obj, &typ, &default_val)) {
        return NULL;
    }

    DcastSpec *spec = dcast_resolve_spec(typ);
    if (spec == NULL) {
        return NULL;
    }

    PyObject *result = dcast_cast_with_default(obj, spec, self->rules, default_val);
    Py_DECREF(spec);
    return result;
}

static PyMethodDef caster_methods[] = {
    {"validate", (PyCFunction)caster_validate, METH_VARARGS | METH_KEYWORDS,
     "validate(obj, typ)\n--\n\n"
     "Return True if obj matches typ under this Caster's rules."},
    {"cast", (PyCFunction)caster_cast, METH_VARARGS | METH_KEYWORDS,
     "cast(obj, typ, *, default=...)\n--\n\n"
     "Cast obj to typ under this Caster's rules."},
    {NULL, NULL, 0, NULL},
};

static PyGetSetDef caster_getset[] = {
    {"rules", caster_get_rules, NULL,
     "Read-only Rule bitmask configured on this Caster.\n\n"
     "Numeric bit values are internal and may change across versions; "
     "use Rule flags in code and rule_names for persistence.", NULL},
    {"rule_names", caster_get_rule_names, NULL,
     "Read-only tuple of enabled rule names on this Caster.", NULL},
    {NULL, NULL, NULL, NULL, NULL},
};

static PyType_Slot caster_type_slots[] = {
    {Py_tp_doc, "Immutable validator and caster with pre-configured coercion rules."},
    {Py_tp_new, caster_new},
    {Py_tp_dealloc, caster_dealloc},
    {Py_tp_repr, caster_repr},
    {Py_tp_richcompare, caster_richcompare},
    {Py_tp_hash, caster_hash},
    {Py_tp_methods, caster_methods},
    {Py_tp_getset, caster_getset},
    {0, NULL},
};

static PyType_Spec caster_type_spec = {
    .name = "solidtape.casting.Caster",
    .basicsize = sizeof(DcastCaster),
    .itemsize = 0,
    .flags = Py_TPFLAGS_DEFAULT,
    .slots = caster_type_slots,
};

int
dcast_caster_init(PyObject *module)
{
    DcastCaster_Type = PyType_FromSpec(&caster_type_spec);
    if (DcastCaster_Type == NULL) {
        return -1;
    }
    if (PyModule_AddObject(module, "Caster", DcastCaster_Type) < 0) {
        Py_DECREF(DcastCaster_Type);
        DcastCaster_Type = NULL;
        return -1;
    }
    Py_INCREF(DcastCaster_Type);
    return 0;
}
