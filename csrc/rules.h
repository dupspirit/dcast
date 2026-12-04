/* Coercion rule bitmask definitions, presets, and parsing. */
#ifndef DCAST_RULES_H
#define DCAST_RULES_H

#include <stdint.h>
#include <Python.h>

typedef struct {
    uint64_t lo;
    uint64_t hi;
} DcastRules;

/* Single source of truth for all coercion rules (bit positions 0..127). */
#define DCAST_RULE_LIST(X)       \
    X(BOOL_FROM_INT)             \
    X(BOOL_FROM_STR)             \
    X(BOOL_FROM_ANY)             \
    X(INT_FROM_BOOL)             \
    X(INT_FROM_FLOAT_EXACT)      \
    X(INT_FROM_FLOAT_TRUNC)      \
    X(INT_FROM_DECIMAL_EXACT)    \
    X(INT_FROM_DECIMAL_TRUNC)    \
    X(INT_FROM_STR)              \
    X(FLOAT_FROM_INT)            \
    X(FLOAT_FROM_BOOL)           \
    X(FLOAT_FROM_DECIMAL)        \
    X(FLOAT_FROM_STR)            \
    X(COMPLEX_FROM_NUMERIC)      \
    X(COMPLEX_FROM_BOOL)         \
    X(COMPLEX_FROM_STR)          \
    X(STR_FROM_NUMERIC)          \
    X(STR_FROM_BOOL)             \
    X(STR_FROM_BYTES)            \
    X(STR_FROM_UUID)             \
    X(STR_FROM_ANY)              \
    X(BYTES_FROM_BYTEARRAY)      \
    X(BYTES_FROM_MEMORYVIEW)     \
    X(BYTES_FROM_STR)            \
    X(BYTEARRAY_FROM_BYTES)      \
    X(BYTEARRAY_FROM_MEMORYVIEW) \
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
    X(SET_FROM_SEQ)              \
    X(SET_FROM_ITER)             \
    X(SET_FROM_STR)              \
    X(DICT_FROM_MAP)             \
    X(DICT_FROM_ITER)            \
    X(DATACLASS_FROM_MAP)        \
    X(DATACLASS_FROM_SEQ)        \
    X(DATACLASS_FROM_ITER)       \
    X(ENUM_FROM_VALUE)           \
    X(ENUM_FROM_NAME)            \
    X(NAMEDTUPLE_FROM_MAP)       \
    X(NAMEDTUPLE_FROM_SEQ)       \
    X(NAMEDTUPLE_FROM_ITER)      \
    X(IGNORE_EXTRA_KEYS)         \
    X(DECIMAL_FROM_INT)          \
    X(DECIMAL_FROM_STR)          \
    X(DECIMAL_FROM_FLOAT)        \
    X(DECIMAL_FROM_BOOL)         \
    X(UUID_FROM_STR)             \
    X(UUID_FROM_BYTES)           \
    X(UUID_FROM_INT)             \
    X(PATH_FROM_STR)             \
    X(DATETIME_FROM_STR)         \
    X(DATETIME_FROM_DATE)        \
    X(DATETIME_FROM_TIMESTAMP)   \
    X(DATE_FROM_STR)             \
    X(DATE_FROM_DATETIME)        \
    X(TIME_FROM_STR)             \
    X(TIME_FROM_DATETIME)        \
    X(TIMEDELTA_FROM_NUMERIC)    \
    X(TIMEDELTA_FROM_STR)

enum {
#define DCAST_ENUM_BIT(name) DCAST_BIT_##name,
    DCAST_RULE_LIST(DCAST_ENUM_BIT)
#undef DCAST_ENUM_BIT
    DCAST_RULE_COUNT
};

typedef char dcast_rule_count_must_fit_128[(DCAST_RULE_COUNT <= 128) ? 1 : -1];

#define DCAST_BIT_LO(b) ((b) < 64 ? (1ULL << ((b) & 63)) : 0ULL)
#define DCAST_BIT_HI(b) ((b) >= 64 ? (1ULL << ((b) & 63)) : 0ULL)
#define DCAST_RULE_MASK(b) ((DcastRules){ DCAST_BIT_LO(b), DCAST_BIT_HI(b) })

#define DCAST_R_BOOL_FROM_INT           DCAST_RULE_MASK(DCAST_BIT_BOOL_FROM_INT)
#define DCAST_R_BOOL_FROM_STR           DCAST_RULE_MASK(DCAST_BIT_BOOL_FROM_STR)
#define DCAST_R_BOOL_FROM_ANY           DCAST_RULE_MASK(DCAST_BIT_BOOL_FROM_ANY)
#define DCAST_R_INT_FROM_BOOL           DCAST_RULE_MASK(DCAST_BIT_INT_FROM_BOOL)
#define DCAST_R_INT_FROM_FLOAT_EXACT    DCAST_RULE_MASK(DCAST_BIT_INT_FROM_FLOAT_EXACT)
#define DCAST_R_INT_FROM_FLOAT_TRUNC    DCAST_RULE_MASK(DCAST_BIT_INT_FROM_FLOAT_TRUNC)
#define DCAST_R_INT_FROM_DECIMAL_EXACT  DCAST_RULE_MASK(DCAST_BIT_INT_FROM_DECIMAL_EXACT)
#define DCAST_R_INT_FROM_DECIMAL_TRUNC  DCAST_RULE_MASK(DCAST_BIT_INT_FROM_DECIMAL_TRUNC)
#define DCAST_R_INT_FROM_STR            DCAST_RULE_MASK(DCAST_BIT_INT_FROM_STR)
#define DCAST_R_FLOAT_FROM_INT          DCAST_RULE_MASK(DCAST_BIT_FLOAT_FROM_INT)
#define DCAST_R_FLOAT_FROM_BOOL         DCAST_RULE_MASK(DCAST_BIT_FLOAT_FROM_BOOL)
#define DCAST_R_FLOAT_FROM_DECIMAL      DCAST_RULE_MASK(DCAST_BIT_FLOAT_FROM_DECIMAL)
#define DCAST_R_FLOAT_FROM_STR          DCAST_RULE_MASK(DCAST_BIT_FLOAT_FROM_STR)
#define DCAST_R_COMPLEX_FROM_NUMERIC    DCAST_RULE_MASK(DCAST_BIT_COMPLEX_FROM_NUMERIC)
#define DCAST_R_COMPLEX_FROM_BOOL       DCAST_RULE_MASK(DCAST_BIT_COMPLEX_FROM_BOOL)
#define DCAST_R_COMPLEX_FROM_STR        DCAST_RULE_MASK(DCAST_BIT_COMPLEX_FROM_STR)
#define DCAST_R_STR_FROM_NUMERIC        DCAST_RULE_MASK(DCAST_BIT_STR_FROM_NUMERIC)
#define DCAST_R_STR_FROM_BOOL           DCAST_RULE_MASK(DCAST_BIT_STR_FROM_BOOL)
#define DCAST_R_STR_FROM_BYTES          DCAST_RULE_MASK(DCAST_BIT_STR_FROM_BYTES)
#define DCAST_R_STR_FROM_UUID           DCAST_RULE_MASK(DCAST_BIT_STR_FROM_UUID)
#define DCAST_R_STR_FROM_ANY            DCAST_RULE_MASK(DCAST_BIT_STR_FROM_ANY)
#define DCAST_R_BYTES_FROM_BYTEARRAY    DCAST_RULE_MASK(DCAST_BIT_BYTES_FROM_BYTEARRAY)
#define DCAST_R_BYTES_FROM_MEMORYVIEW   DCAST_RULE_MASK(DCAST_BIT_BYTES_FROM_MEMORYVIEW)
#define DCAST_R_BYTES_FROM_STR          DCAST_RULE_MASK(DCAST_BIT_BYTES_FROM_STR)
#define DCAST_R_BYTEARRAY_FROM_BYTES    DCAST_RULE_MASK(DCAST_BIT_BYTEARRAY_FROM_BYTES)
#define DCAST_R_BYTEARRAY_FROM_MEMORYVIEW DCAST_RULE_MASK(DCAST_BIT_BYTEARRAY_FROM_MEMORYVIEW)
#define DCAST_R_BYTEARRAY_FROM_STR      DCAST_RULE_MASK(DCAST_BIT_BYTEARRAY_FROM_STR)
#define DCAST_R_LIST_FROM_TUPLE         DCAST_RULE_MASK(DCAST_BIT_LIST_FROM_TUPLE)
#define DCAST_R_LIST_FROM_SET           DCAST_RULE_MASK(DCAST_BIT_LIST_FROM_SET)
#define DCAST_R_LIST_FROM_ITER          DCAST_RULE_MASK(DCAST_BIT_LIST_FROM_ITER)
#define DCAST_R_LIST_FROM_STR           DCAST_RULE_MASK(DCAST_BIT_LIST_FROM_STR)
#define DCAST_R_TUPLE_FROM_LIST         DCAST_RULE_MASK(DCAST_BIT_TUPLE_FROM_LIST)
#define DCAST_R_TUPLE_FROM_SET          DCAST_RULE_MASK(DCAST_BIT_TUPLE_FROM_SET)
#define DCAST_R_TUPLE_FROM_ITER         DCAST_RULE_MASK(DCAST_BIT_TUPLE_FROM_ITER)
#define DCAST_R_TUPLE_FROM_STR          DCAST_RULE_MASK(DCAST_BIT_TUPLE_FROM_STR)
#define DCAST_R_SET_FROM_ANYSET         DCAST_RULE_MASK(DCAST_BIT_SET_FROM_ANYSET)
#define DCAST_R_SET_FROM_SEQ            DCAST_RULE_MASK(DCAST_BIT_SET_FROM_SEQ)
#define DCAST_R_SET_FROM_ITER           DCAST_RULE_MASK(DCAST_BIT_SET_FROM_ITER)
#define DCAST_R_SET_FROM_STR            DCAST_RULE_MASK(DCAST_BIT_SET_FROM_STR)
#define DCAST_R_DICT_FROM_MAP           DCAST_RULE_MASK(DCAST_BIT_DICT_FROM_MAP)
#define DCAST_R_DICT_FROM_ITER          DCAST_RULE_MASK(DCAST_BIT_DICT_FROM_ITER)
#define DCAST_R_DATACLASS_FROM_MAP      DCAST_RULE_MASK(DCAST_BIT_DATACLASS_FROM_MAP)
#define DCAST_R_DATACLASS_FROM_SEQ      DCAST_RULE_MASK(DCAST_BIT_DATACLASS_FROM_SEQ)
#define DCAST_R_DATACLASS_FROM_ITER     DCAST_RULE_MASK(DCAST_BIT_DATACLASS_FROM_ITER)
#define DCAST_R_ENUM_FROM_VALUE         DCAST_RULE_MASK(DCAST_BIT_ENUM_FROM_VALUE)
#define DCAST_R_ENUM_FROM_NAME          DCAST_RULE_MASK(DCAST_BIT_ENUM_FROM_NAME)
#define DCAST_R_NAMEDTUPLE_FROM_MAP     DCAST_RULE_MASK(DCAST_BIT_NAMEDTUPLE_FROM_MAP)
#define DCAST_R_NAMEDTUPLE_FROM_SEQ     DCAST_RULE_MASK(DCAST_BIT_NAMEDTUPLE_FROM_SEQ)
#define DCAST_R_NAMEDTUPLE_FROM_ITER    DCAST_RULE_MASK(DCAST_BIT_NAMEDTUPLE_FROM_ITER)
#define DCAST_R_IGNORE_EXTRA_KEYS       DCAST_RULE_MASK(DCAST_BIT_IGNORE_EXTRA_KEYS)
#define DCAST_R_DECIMAL_FROM_INT        DCAST_RULE_MASK(DCAST_BIT_DECIMAL_FROM_INT)
#define DCAST_R_DECIMAL_FROM_STR        DCAST_RULE_MASK(DCAST_BIT_DECIMAL_FROM_STR)
#define DCAST_R_DECIMAL_FROM_FLOAT      DCAST_RULE_MASK(DCAST_BIT_DECIMAL_FROM_FLOAT)
#define DCAST_R_DECIMAL_FROM_BOOL       DCAST_RULE_MASK(DCAST_BIT_DECIMAL_FROM_BOOL)
#define DCAST_R_UUID_FROM_STR           DCAST_RULE_MASK(DCAST_BIT_UUID_FROM_STR)
#define DCAST_R_UUID_FROM_BYTES         DCAST_RULE_MASK(DCAST_BIT_UUID_FROM_BYTES)
#define DCAST_R_UUID_FROM_INT           DCAST_RULE_MASK(DCAST_BIT_UUID_FROM_INT)
#define DCAST_R_PATH_FROM_STR           DCAST_RULE_MASK(DCAST_BIT_PATH_FROM_STR)
#define DCAST_R_DATETIME_FROM_STR       DCAST_RULE_MASK(DCAST_BIT_DATETIME_FROM_STR)
#define DCAST_R_DATETIME_FROM_DATE      DCAST_RULE_MASK(DCAST_BIT_DATETIME_FROM_DATE)
#define DCAST_R_DATETIME_FROM_TIMESTAMP DCAST_RULE_MASK(DCAST_BIT_DATETIME_FROM_TIMESTAMP)
#define DCAST_R_DATE_FROM_STR           DCAST_RULE_MASK(DCAST_BIT_DATE_FROM_STR)
#define DCAST_R_DATE_FROM_DATETIME      DCAST_RULE_MASK(DCAST_BIT_DATE_FROM_DATETIME)
#define DCAST_R_TIME_FROM_STR           DCAST_RULE_MASK(DCAST_BIT_TIME_FROM_STR)
#define DCAST_R_TIME_FROM_DATETIME      DCAST_RULE_MASK(DCAST_BIT_TIME_FROM_DATETIME)
#define DCAST_R_TIMEDELTA_FROM_NUMERIC  DCAST_RULE_MASK(DCAST_BIT_TIMEDELTA_FROM_NUMERIC)
#define DCAST_R_TIMEDELTA_FROM_STR      DCAST_RULE_MASK(DCAST_BIT_TIMEDELTA_FROM_STR)

#define DCAST_BASIC_RULE_LIST(X) \
    X(BOOL_FROM_INT)             \
    X(BOOL_FROM_STR)             \
    X(INT_FROM_BOOL)             \
    X(INT_FROM_FLOAT_EXACT)      \
    X(INT_FROM_DECIMAL_EXACT)    \
    X(INT_FROM_STR)              \
    X(FLOAT_FROM_INT)            \
    X(FLOAT_FROM_STR)            \
    X(COMPLEX_FROM_NUMERIC)      \
    X(COMPLEX_FROM_STR)          \
    X(STR_FROM_NUMERIC)          \
    X(STR_FROM_BYTES)            \
    X(STR_FROM_UUID)             \
    X(BYTES_FROM_BYTEARRAY)      \
    X(BYTES_FROM_MEMORYVIEW)     \
    X(BYTES_FROM_STR)            \
    X(BYTEARRAY_FROM_BYTES)      \
    X(BYTEARRAY_FROM_MEMORYVIEW) \
    X(BYTEARRAY_FROM_STR)        \
    X(LIST_FROM_TUPLE)           \
    X(TUPLE_FROM_LIST)           \
    X(SET_FROM_ANYSET)           \
    X(SET_FROM_SEQ)              \
    X(DICT_FROM_MAP)             \
    X(DATACLASS_FROM_MAP)        \
    X(DATACLASS_FROM_SEQ)        \
    X(ENUM_FROM_VALUE)           \
    X(NAMEDTUPLE_FROM_MAP)       \
    X(NAMEDTUPLE_FROM_SEQ)       \
    X(DECIMAL_FROM_INT)          \
    X(DECIMAL_FROM_STR)          \
    X(UUID_FROM_STR)             \
    X(UUID_FROM_BYTES)           \
    X(PATH_FROM_STR)             \
    X(DATETIME_FROM_STR)         \
    X(DATE_FROM_STR)             \
    X(TIME_FROM_STR)             \
    X(TIMEDELTA_FROM_NUMERIC)    \
    X(TIMEDELTA_FROM_STR)

#define DCAST_EXTENDED_ONLY_RULE_LIST(X) \
    X(FLOAT_FROM_BOOL)                   \
    X(FLOAT_FROM_DECIMAL)                \
    X(COMPLEX_FROM_BOOL)                 \
    X(STR_FROM_BOOL)                     \
    X(LIST_FROM_SET)                     \
    X(LIST_FROM_ITER)                    \
    X(TUPLE_FROM_SET)                    \
    X(TUPLE_FROM_ITER)                   \
    X(SET_FROM_ITER)                     \
    X(DICT_FROM_ITER)                    \
    X(DATACLASS_FROM_ITER)               \
    X(ENUM_FROM_NAME)                    \
    X(NAMEDTUPLE_FROM_ITER)              \
    X(IGNORE_EXTRA_KEYS)                 \
    X(DECIMAL_FROM_FLOAT)                \
    X(DECIMAL_FROM_BOOL)                 \
    X(UUID_FROM_INT)                     \
    X(DATETIME_FROM_DATE)                \
    X(DATETIME_FROM_TIMESTAMP)           \
    X(DATE_FROM_DATETIME)                \
    X(TIME_FROM_DATETIME)

#define DCAST_UNSAFE_RULE_LIST(X) \
    X(BOOL_FROM_ANY)              \
    X(INT_FROM_FLOAT_TRUNC)       \
    X(INT_FROM_DECIMAL_TRUNC)     \
    X(STR_FROM_ANY)               \
    X(LIST_FROM_STR)              \
    X(TUPLE_FROM_STR)             \
    X(SET_FROM_STR)

#define DCAST_OR_LO(name) | DCAST_BIT_LO(DCAST_BIT_##name)
#define DCAST_OR_HI(name) | DCAST_BIT_HI(DCAST_BIT_##name)

#define DCAST_RULES_NONE_LO 0ULL
#define DCAST_RULES_NONE_HI 0ULL
#define DCAST_RULES_NONE ((DcastRules){ DCAST_RULES_NONE_LO, DCAST_RULES_NONE_HI })

#define DCAST_RULES_BASIC_LO (0ULL DCAST_BASIC_RULE_LIST(DCAST_OR_LO))
#define DCAST_RULES_BASIC_HI (0ULL DCAST_BASIC_RULE_LIST(DCAST_OR_HI))
#define DCAST_RULES_BASIC ((DcastRules){ DCAST_RULES_BASIC_LO, DCAST_RULES_BASIC_HI })

#define DCAST_RULES_EXTENDED_LO (DCAST_RULES_BASIC_LO DCAST_EXTENDED_ONLY_RULE_LIST(DCAST_OR_LO))
#define DCAST_RULES_EXTENDED_HI (DCAST_RULES_BASIC_HI DCAST_EXTENDED_ONLY_RULE_LIST(DCAST_OR_HI))
#define DCAST_RULES_EXTENDED ((DcastRules){ DCAST_RULES_EXTENDED_LO, DCAST_RULES_EXTENDED_HI })

#define DCAST_RULES_UNSAFE_LO (0ULL DCAST_UNSAFE_RULE_LIST(DCAST_OR_LO))
#define DCAST_RULES_UNSAFE_HI (0ULL DCAST_UNSAFE_RULE_LIST(DCAST_OR_HI))
#define DCAST_RULES_UNSAFE ((DcastRules){ DCAST_RULES_UNSAFE_LO, DCAST_RULES_UNSAFE_HI })

#define DCAST_RULES_ALL_LO \
    ((DCAST_RULE_COUNT) >= 64 ? ~0ULL : ((1ULL << ((DCAST_RULE_COUNT) & 63)) - 1ULL))
#define DCAST_RULES_ALL_HI \
    ((DCAST_RULE_COUNT) <= 64 ? 0ULL : \
     ((DCAST_RULE_COUNT) == 128 ? ~0ULL : ((1ULL << ((DCAST_RULE_COUNT) & 63)) - 1ULL)))
#define DCAST_RULES_ALL ((DcastRules){ DCAST_RULES_ALL_LO, DCAST_RULES_ALL_HI })

static inline int
dcast_rules_is_none(DcastRules r)
{
    return r.lo == 0ULL && r.hi == 0ULL;
}

static inline int
dcast_rules_eq(DcastRules a, DcastRules b)
{
    return a.lo == b.lo && a.hi == b.hi;
}

static inline int
dcast_rules_any(DcastRules r, DcastRules mask)
{
    return ((r.lo & mask.lo) | (r.hi & mask.hi)) != 0ULL;
}

static inline int
dcast_rules_has_all(DcastRules r, DcastRules mask)
{
    return (r.lo & mask.lo) == mask.lo && (r.hi & mask.hi) == mask.hi;
}

static inline DcastRules
dcast_rules_or(DcastRules a, DcastRules b)
{
    DcastRules out = { a.lo | b.lo, a.hi | b.hi };
    return out;
}

static inline DcastRules
dcast_rules_andnot(DcastRules a, DcastRules b)
{
    DcastRules out = { a.lo & ~b.lo, a.hi & ~b.hi };
    return out;
}

int dcast_rules_init(PyObject *module);
int dcast_parse_rules(PyObject *obj, DcastRules *out);
PyObject *dcast_rules_to_py(DcastRules rules);
PyObject *dcast_rules_to_names(DcastRules rules);
PyObject *dcast_rules_format_repr(DcastRules rules);

PyObject *dcast_py_set_rule_type(PyObject *self, PyObject *arg);

#endif /* DCAST_RULES_H */
