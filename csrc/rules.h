/* Coercion rule bitmask definitions, presets, and parsing. */
#ifndef DCAST_RULES_H
#define DCAST_RULES_H

#include <stdint.h>
#include <Python.h>

typedef uint64_t DcastRules;

/* Single source of truth for all coercion rules (bit positions 0..38). */
#define DCAST_RULE_LIST(X)       \
    X(BOOL_FROM_INT)             \
    X(BOOL_FROM_STR)             \
    X(BOOL_FROM_ANY)             \
    X(INT_FROM_BOOL)             \
    X(INT_FROM_FLOAT_EXACT)      \
    X(INT_FROM_FLOAT_TRUNC)      \
    X(INT_FROM_STR)              \
    X(FLOAT_FROM_INT)            \
    X(FLOAT_FROM_BOOL)           \
    X(FLOAT_FROM_STR)            \
    X(COMPLEX_FROM_NUMERIC)      \
    X(COMPLEX_FROM_BOOL)         \
    X(COMPLEX_FROM_STR)          \
    X(STR_FROM_NUMERIC)          \
    X(STR_FROM_BOOL)             \
    X(STR_FROM_BYTES)            \
    X(STR_FROM_ANY)              \
    X(BYTES_FROM_BYTEARRAY)      \
    X(BYTES_FROM_STR)            \
    X(BYTEARRAY_FROM_BYTES)      \
    X(BYTEARRAY_FROM_STR)        \
    X(LIST_FROM_TUPLE)           \
    X(LIST_FROM_SET)             \
    X(LIST_FROM_ITER)            \
    X(LIST_FROM_STR)             \
    X(TUPLE_FROM_LIST)           \
    X(TUPLE_FROM_SET)            \
    X(TUPLE_FROM_ITER)           \
    X(TUPLE_FROM_STR)            \
    X(SET_FROM_ANYSET)           \
    X(SET_FROM_LIST)             \
    X(SET_FROM_TUPLE)            \
    X(SET_FROM_ITER)             \
    X(SET_FROM_STR)              \
    X(DICT_FROM_MAP)             \
    X(DICT_FROM_ITER)            \
    X(DATACLASS_FROM_MAP)        \
    X(DATACLASS_FROM_SEQ)        \
    X(DATACLASS_FROM_ITER)

enum {
#define DCAST_ENUM_BIT(name) DCAST_BIT_##name,
    DCAST_RULE_LIST(DCAST_ENUM_BIT)
#undef DCAST_ENUM_BIT
    DCAST_RULE_COUNT
};

#define DCAST_R_BOOL_FROM_INT        (1ULL << DCAST_BIT_BOOL_FROM_INT)
#define DCAST_R_BOOL_FROM_STR        (1ULL << DCAST_BIT_BOOL_FROM_STR)
#define DCAST_R_BOOL_FROM_ANY        (1ULL << DCAST_BIT_BOOL_FROM_ANY)
#define DCAST_R_INT_FROM_BOOL        (1ULL << DCAST_BIT_INT_FROM_BOOL)
#define DCAST_R_INT_FROM_FLOAT_EXACT (1ULL << DCAST_BIT_INT_FROM_FLOAT_EXACT)
#define DCAST_R_INT_FROM_FLOAT_TRUNC (1ULL << DCAST_BIT_INT_FROM_FLOAT_TRUNC)
#define DCAST_R_INT_FROM_STR         (1ULL << DCAST_BIT_INT_FROM_STR)
#define DCAST_R_FLOAT_FROM_INT       (1ULL << DCAST_BIT_FLOAT_FROM_INT)
#define DCAST_R_FLOAT_FROM_BOOL      (1ULL << DCAST_BIT_FLOAT_FROM_BOOL)
#define DCAST_R_FLOAT_FROM_STR       (1ULL << DCAST_BIT_FLOAT_FROM_STR)
#define DCAST_R_COMPLEX_FROM_NUMERIC (1ULL << DCAST_BIT_COMPLEX_FROM_NUMERIC)
#define DCAST_R_COMPLEX_FROM_BOOL    (1ULL << DCAST_BIT_COMPLEX_FROM_BOOL)
#define DCAST_R_COMPLEX_FROM_STR     (1ULL << DCAST_BIT_COMPLEX_FROM_STR)
#define DCAST_R_STR_FROM_NUMERIC     (1ULL << DCAST_BIT_STR_FROM_NUMERIC)
#define DCAST_R_STR_FROM_BOOL        (1ULL << DCAST_BIT_STR_FROM_BOOL)
#define DCAST_R_STR_FROM_BYTES       (1ULL << DCAST_BIT_STR_FROM_BYTES)
#define DCAST_R_STR_FROM_ANY         (1ULL << DCAST_BIT_STR_FROM_ANY)
#define DCAST_R_BYTES_FROM_BYTEARRAY (1ULL << DCAST_BIT_BYTES_FROM_BYTEARRAY)
#define DCAST_R_BYTES_FROM_STR       (1ULL << DCAST_BIT_BYTES_FROM_STR)
#define DCAST_R_BYTEARRAY_FROM_BYTES (1ULL << DCAST_BIT_BYTEARRAY_FROM_BYTES)
#define DCAST_R_BYTEARRAY_FROM_STR   (1ULL << DCAST_BIT_BYTEARRAY_FROM_STR)
#define DCAST_R_LIST_FROM_TUPLE      (1ULL << DCAST_BIT_LIST_FROM_TUPLE)
#define DCAST_R_LIST_FROM_SET        (1ULL << DCAST_BIT_LIST_FROM_SET)
#define DCAST_R_LIST_FROM_ITER       (1ULL << DCAST_BIT_LIST_FROM_ITER)
#define DCAST_R_LIST_FROM_STR        (1ULL << DCAST_BIT_LIST_FROM_STR)
#define DCAST_R_TUPLE_FROM_LIST      (1ULL << DCAST_BIT_TUPLE_FROM_LIST)
#define DCAST_R_TUPLE_FROM_SET       (1ULL << DCAST_BIT_TUPLE_FROM_SET)
#define DCAST_R_TUPLE_FROM_ITER      (1ULL << DCAST_BIT_TUPLE_FROM_ITER)
#define DCAST_R_TUPLE_FROM_STR       (1ULL << DCAST_BIT_TUPLE_FROM_STR)
#define DCAST_R_SET_FROM_ANYSET      (1ULL << DCAST_BIT_SET_FROM_ANYSET)
#define DCAST_R_SET_FROM_LIST        (1ULL << DCAST_BIT_SET_FROM_LIST)
#define DCAST_R_SET_FROM_TUPLE       (1ULL << DCAST_BIT_SET_FROM_TUPLE)
#define DCAST_R_SET_FROM_ITER        (1ULL << DCAST_BIT_SET_FROM_ITER)
#define DCAST_R_SET_FROM_STR         (1ULL << DCAST_BIT_SET_FROM_STR)
#define DCAST_R_DICT_FROM_MAP        (1ULL << DCAST_BIT_DICT_FROM_MAP)
#define DCAST_R_DICT_FROM_ITER       (1ULL << DCAST_BIT_DICT_FROM_ITER)
#define DCAST_R_DATACLASS_FROM_MAP   (1ULL << DCAST_BIT_DATACLASS_FROM_MAP)
#define DCAST_R_DATACLASS_FROM_SEQ   (1ULL << DCAST_BIT_DATACLASS_FROM_SEQ)
#define DCAST_R_DATACLASS_FROM_ITER  (1ULL << DCAST_BIT_DATACLASS_FROM_ITER)

#define DCAST_RULES_NONE 0ULL

#define DCAST_RULES_BASIC (          \
    DCAST_R_BOOL_FROM_INT        |   \
    DCAST_R_BOOL_FROM_STR        |   \
    DCAST_R_INT_FROM_BOOL        |   \
    DCAST_R_INT_FROM_FLOAT_EXACT |   \
    DCAST_R_INT_FROM_STR         |   \
    DCAST_R_FLOAT_FROM_INT       |   \
    DCAST_R_FLOAT_FROM_STR       |   \
    DCAST_R_COMPLEX_FROM_NUMERIC |   \
    DCAST_R_COMPLEX_FROM_STR     |   \
    DCAST_R_STR_FROM_NUMERIC     |   \
    DCAST_R_STR_FROM_BYTES       |   \
    DCAST_R_BYTES_FROM_BYTEARRAY |   \
    DCAST_R_BYTES_FROM_STR       |   \
    DCAST_R_BYTEARRAY_FROM_BYTES |   \
    DCAST_R_BYTEARRAY_FROM_STR   |   \
    DCAST_R_LIST_FROM_TUPLE      |   \
    DCAST_R_TUPLE_FROM_LIST      |   \
    DCAST_R_SET_FROM_ANYSET      |   \
    DCAST_R_SET_FROM_LIST        |   \
    DCAST_R_SET_FROM_TUPLE       |   \
    DCAST_R_DICT_FROM_MAP        |   \
    DCAST_R_DATACLASS_FROM_MAP   |   \
    DCAST_R_DATACLASS_FROM_SEQ)

#define DCAST_RULES_EXTENDED (       \
    DCAST_RULES_BASIC            |   \
    DCAST_R_FLOAT_FROM_BOOL      |   \
    DCAST_R_COMPLEX_FROM_BOOL    |   \
    DCAST_R_STR_FROM_BOOL        |   \
    DCAST_R_LIST_FROM_SET        |   \
    DCAST_R_LIST_FROM_ITER       |   \
    DCAST_R_TUPLE_FROM_SET       |   \
    DCAST_R_TUPLE_FROM_ITER      |   \
    DCAST_R_SET_FROM_ITER        |   \
    DCAST_R_DICT_FROM_ITER       |   \
    DCAST_R_DATACLASS_FROM_ITER)

#define DCAST_RULES_UNSAFE (         \
    DCAST_R_BOOL_FROM_ANY        |   \
    DCAST_R_INT_FROM_FLOAT_TRUNC |   \
    DCAST_R_STR_FROM_ANY         |   \
    DCAST_R_LIST_FROM_STR        |   \
    DCAST_R_TUPLE_FROM_STR       |   \
    DCAST_R_SET_FROM_STR)

#define DCAST_RULES_ALL ((1ULL << DCAST_RULE_COUNT) - 1ULL)

int dcast_rules_init(PyObject *module);
int dcast_parse_rules(PyObject *obj, DcastRules *out);
PyObject *dcast_rules_to_py(DcastRules rules);
PyObject *dcast_rules_to_names(DcastRules rules);
PyObject *dcast_rules_format_repr(DcastRules rules);

PyObject *dcast_py_set_rule_type(PyObject *self, PyObject *arg);

#endif /* DCAST_RULES_H */
