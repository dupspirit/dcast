/* Type specification resolution and caching. */
#ifndef DCAST_SPEC_H
#define DCAST_SPEC_H

#include <Python.h>

typedef enum {
    SPEC_ANY = 0,
    SPEC_NONE,
    SPEC_BOOL,
    SPEC_INT,
    SPEC_FLOAT,
    SPEC_STR,
    SPEC_BYTES,
    SPEC_BYTEARRAY,
    SPEC_COMPLEX,
    SPEC_LIST,
    SPEC_TUPLE_VAR,
    SPEC_TUPLE_FIXED,
    SPEC_SET,
    SPEC_FROZENSET,
    SPEC_DICT,
    SPEC_UNION,
    SPEC_DATACLASS,
    SPEC_LITERAL,
    SPEC_ENUM,
    SPEC_TYPEDDICT,
    SPEC_NAMEDTUPLE,
    SPEC_DECIMAL,
    SPEC_UUID,
    SPEC_PATH,
    SPEC_DATETIME,
    SPEC_DATE,
    SPEC_TIME,
    SPEC_TIMEDELTA,
    SPEC_CONSTRAINED,
} SpecKind;

struct DcastSpec;

typedef struct {
    PyObject *fn;
    PyObject *src;
} DcastPattern;

typedef struct {
    struct DcastSpec *inner;
    Py_ssize_t min_len;
    Py_ssize_t max_len;
    PyObject *gt;
    PyObject *ge;
    PyObject *lt;
    PyObject *le;
    DcastPattern *patterns;
    Py_ssize_t pattern_count;
    PyObject **predicates;
    Py_ssize_t pred_count;
} DcastConstrained;

typedef struct {
    PyObject *name;
    struct DcastSpec *spec;
    int has_default;
    int kw_only;
} DcastField;

typedef struct {
    PyObject *name;
    struct DcastSpec *spec;
    int required;
} DcastTypedDictField;

typedef struct DcastSpec {
    PyObject_HEAD
    SpecKind kind;
    union {
        struct {
            struct DcastSpec *item;
        } list;
        struct {
            struct DcastSpec *item;
        } tuple_var;
        struct {
            struct DcastSpec **items;
            Py_ssize_t count;
        } tuple_fixed;
        struct {
            struct DcastSpec *item;
        } set;
        struct {
            struct DcastSpec *item;
        } frozenset;
        struct {
            struct DcastSpec *key;
            struct DcastSpec *value;
        } dict;
        struct {
            struct DcastSpec **items;
            Py_ssize_t count;
        } union_;
        struct {
            PyObject *cls;
            DcastField *fields;
            Py_ssize_t count;
        } dataclass;
        struct {
            PyObject **values;
            Py_ssize_t count;
        } literal;
        struct {
            PyObject *cls;
            struct DcastSpec *value_spec;
        } enum_;
        struct {
            PyObject *cls;
            DcastTypedDictField *fields;
            Py_ssize_t count;
        } typeddict;
        struct {
            PyObject *cls;
            DcastField *fields;
            Py_ssize_t count;
        } namedtuple;
        struct {
            PyObject *cls;
            PyObject *aux1;  /* date_cls for SPEC_DATETIME; datetime_cls for SPEC_DATE */
            PyObject *aux2;  /* (utc_epoch, timedelta_cls) for SPEC_DATETIME */
        } stdlib;
        DcastConstrained constrained;
    } data;
} DcastSpec;

extern PyObject *DcastSpec_Type;
extern PyObject *DcastValidationError;
extern PyObject *DcastMappingABC;

int dcast_spec_init(PyObject *module);
DcastSpec *dcast_resolve_spec(PyObject *typ);

/* Python-callable factory and setup functions exposed on dcast._core. */
PyObject *dcast_py_set_compiler(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_primitive(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_list(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_tuple_var(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_tuple_fixed(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_set(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_frozenset(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_dict(PyObject *self, PyObject *args);
PyObject *dcast_py_spec_union(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_dataclass_new(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_dataclass_set_fields(PyObject *self, PyObject *args);
PyObject *dcast_py_spec_literal(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_enum(PyObject *self, PyObject *args);
PyObject *dcast_py_spec_typeddict_new(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_typeddict_set_fields(PyObject *self, PyObject *args);
PyObject *dcast_py_spec_namedtuple_new(PyObject *self, PyObject *arg);
PyObject *dcast_py_spec_namedtuple_set_fields(PyObject *self, PyObject *args);
PyObject *dcast_py_spec_stdlib(PyObject *self, PyObject *args);
PyObject *dcast_py_spec_constrained(PyObject *self, PyObject *args);

#endif /* DCAST_SPEC_H */
