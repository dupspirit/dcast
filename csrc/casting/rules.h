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
    X(INT_TO_BOOL)               \
    X(STR_TO_BOOL)               \
    X(ANY_TO_BOOL)               \
    X(BOOL_TO_INT)               \
    X(FLOAT_TO_INT_EXACT)        \
    X(FLOAT_TO_INT_TRUNC)        \
    X(DECIMAL_TO_INT_EXACT)      \
    X(DECIMAL_TO_INT_TRUNC)      \
    X(STR_TO_INT)                \
    X(INT_TO_FLOAT)              \
    X(BOOL_TO_FLOAT)             \
    X(DECIMAL_TO_FLOAT)          \
    X(STR_TO_FLOAT)              \
    X(NUMERIC_TO_COMPLEX)        \
    X(BOOL_TO_COMPLEX)           \
    X(STR_TO_COMPLEX)            \
    X(NUMERIC_TO_STR)            \
    X(BOOL_TO_STR)               \
    X(BYTES_TO_STR)              \
    X(UUID_TO_STR)               \
    X(PATH_TO_STR)               \
    X(DATETIME_TO_STR)           \
    X(DATE_TO_STR)               \
    X(TIME_TO_STR)               \
    X(ANY_TO_STR)                \
    X(BYTEARRAY_TO_BYTES)        \
    X(MEMORYVIEW_TO_BYTES)       \
    X(STR_TO_BYTES)              \
    X(UUID_TO_BYTES)             \
    X(BYTES_TO_BYTEARRAY)        \
    X(MEMORYVIEW_TO_BYTEARRAY)   \
    X(STR_TO_BYTEARRAY)          \
    X(TUPLE_TO_LIST)             \
    X(SET_TO_LIST)               \
    X(ITER_TO_LIST)              \
    X(STR_TO_LIST)               \
    X(LIST_TO_TUPLE)             \
    X(SET_TO_TUPLE)              \
    X(ITER_TO_TUPLE)             \
    X(STR_TO_TUPLE)              \
    X(SET_TO_FROZENSET)              \
    X(FROZENSET_TO_SET)              \
    X(SEQ_TO_SET)                \
    X(ITER_TO_SET)               \
    X(STR_TO_SET)                \
    X(MAP_TO_DICT)               \
    X(ITER_TO_DICT)              \
    X(DATACLASS_TO_DICT)         \
    X(NAMEDTUPLE_TO_DICT)        \
    X(MAP_TO_DATACLASS)          \
    X(SEQ_TO_DATACLASS)          \
    X(ITER_TO_DATACLASS)         \
    X(VALUE_TO_ENUM)             \
    X(NAME_TO_ENUM)              \
    X(ENUM_TO_VALUE)             \
    X(MAP_TO_NAMEDTUPLE)         \
    X(SEQ_TO_NAMEDTUPLE)         \
    X(ITER_TO_NAMEDTUPLE)        \
    X(IGNORE_EXTRA_KEYS)         \
    X(INT_TO_DECIMAL)            \
    X(STR_TO_DECIMAL)            \
    X(FLOAT_TO_DECIMAL)          \
    X(BOOL_TO_DECIMAL)           \
    X(STR_TO_UUID)               \
    X(BYTES_TO_UUID)             \
    X(INT_TO_UUID)               \
    X(STR_TO_PATH)               \
    X(BYTES_TO_PATH)             \
    X(STR_TO_DATETIME)           \
    X(DATE_TO_DATETIME)          \
    X(TIMESTAMP_TO_DATETIME)     \
    X(DATETIME_TO_TIMESTAMP)     \
    X(STR_TO_DATE)               \
    X(DATETIME_TO_DATE)          \
    X(STR_TO_TIME)               \
    X(DATETIME_TO_TIME)          \
    X(NUMERIC_TO_TIMEDELTA)      \
    X(STR_TO_TIMEDELTA)          \
    X(TIMEDELTA_TO_FLOAT)        \
    X(TIMESTAMP_LOCAL_TIME)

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

#define DCAST_R_INT_TO_BOOL              DCAST_RULE_MASK(DCAST_BIT_INT_TO_BOOL)
#define DCAST_R_STR_TO_BOOL              DCAST_RULE_MASK(DCAST_BIT_STR_TO_BOOL)
#define DCAST_R_ANY_TO_BOOL              DCAST_RULE_MASK(DCAST_BIT_ANY_TO_BOOL)
#define DCAST_R_BOOL_TO_INT              DCAST_RULE_MASK(DCAST_BIT_BOOL_TO_INT)
#define DCAST_R_FLOAT_TO_INT_EXACT       DCAST_RULE_MASK(DCAST_BIT_FLOAT_TO_INT_EXACT)
#define DCAST_R_FLOAT_TO_INT_TRUNC       DCAST_RULE_MASK(DCAST_BIT_FLOAT_TO_INT_TRUNC)
#define DCAST_R_DECIMAL_TO_INT_EXACT     DCAST_RULE_MASK(DCAST_BIT_DECIMAL_TO_INT_EXACT)
#define DCAST_R_DECIMAL_TO_INT_TRUNC     DCAST_RULE_MASK(DCAST_BIT_DECIMAL_TO_INT_TRUNC)
#define DCAST_R_STR_TO_INT               DCAST_RULE_MASK(DCAST_BIT_STR_TO_INT)
#define DCAST_R_INT_TO_FLOAT             DCAST_RULE_MASK(DCAST_BIT_INT_TO_FLOAT)
#define DCAST_R_BOOL_TO_FLOAT            DCAST_RULE_MASK(DCAST_BIT_BOOL_TO_FLOAT)
#define DCAST_R_DECIMAL_TO_FLOAT         DCAST_RULE_MASK(DCAST_BIT_DECIMAL_TO_FLOAT)
#define DCAST_R_STR_TO_FLOAT             DCAST_RULE_MASK(DCAST_BIT_STR_TO_FLOAT)
#define DCAST_R_NUMERIC_TO_COMPLEX       DCAST_RULE_MASK(DCAST_BIT_NUMERIC_TO_COMPLEX)
#define DCAST_R_BOOL_TO_COMPLEX          DCAST_RULE_MASK(DCAST_BIT_BOOL_TO_COMPLEX)
#define DCAST_R_STR_TO_COMPLEX           DCAST_RULE_MASK(DCAST_BIT_STR_TO_COMPLEX)
#define DCAST_R_NUMERIC_TO_STR           DCAST_RULE_MASK(DCAST_BIT_NUMERIC_TO_STR)
#define DCAST_R_BOOL_TO_STR              DCAST_RULE_MASK(DCAST_BIT_BOOL_TO_STR)
#define DCAST_R_BYTES_TO_STR             DCAST_RULE_MASK(DCAST_BIT_BYTES_TO_STR)
#define DCAST_R_UUID_TO_STR              DCAST_RULE_MASK(DCAST_BIT_UUID_TO_STR)
#define DCAST_R_PATH_TO_STR              DCAST_RULE_MASK(DCAST_BIT_PATH_TO_STR)
#define DCAST_R_DATETIME_TO_STR          DCAST_RULE_MASK(DCAST_BIT_DATETIME_TO_STR)
#define DCAST_R_DATE_TO_STR              DCAST_RULE_MASK(DCAST_BIT_DATE_TO_STR)
#define DCAST_R_TIME_TO_STR              DCAST_RULE_MASK(DCAST_BIT_TIME_TO_STR)
#define DCAST_R_ANY_TO_STR               DCAST_RULE_MASK(DCAST_BIT_ANY_TO_STR)
#define DCAST_R_BYTEARRAY_TO_BYTES       DCAST_RULE_MASK(DCAST_BIT_BYTEARRAY_TO_BYTES)
#define DCAST_R_MEMORYVIEW_TO_BYTES      DCAST_RULE_MASK(DCAST_BIT_MEMORYVIEW_TO_BYTES)
#define DCAST_R_STR_TO_BYTES             DCAST_RULE_MASK(DCAST_BIT_STR_TO_BYTES)
#define DCAST_R_UUID_TO_BYTES            DCAST_RULE_MASK(DCAST_BIT_UUID_TO_BYTES)
#define DCAST_R_BYTES_TO_BYTEARRAY       DCAST_RULE_MASK(DCAST_BIT_BYTES_TO_BYTEARRAY)
#define DCAST_R_MEMORYVIEW_TO_BYTEARRAY  DCAST_RULE_MASK(DCAST_BIT_MEMORYVIEW_TO_BYTEARRAY)
#define DCAST_R_STR_TO_BYTEARRAY         DCAST_RULE_MASK(DCAST_BIT_STR_TO_BYTEARRAY)
#define DCAST_R_TUPLE_TO_LIST            DCAST_RULE_MASK(DCAST_BIT_TUPLE_TO_LIST)
#define DCAST_R_SET_TO_LIST              DCAST_RULE_MASK(DCAST_BIT_SET_TO_LIST)
#define DCAST_R_ITER_TO_LIST             DCAST_RULE_MASK(DCAST_BIT_ITER_TO_LIST)
#define DCAST_R_STR_TO_LIST              DCAST_RULE_MASK(DCAST_BIT_STR_TO_LIST)
#define DCAST_R_LIST_TO_TUPLE            DCAST_RULE_MASK(DCAST_BIT_LIST_TO_TUPLE)
#define DCAST_R_SET_TO_TUPLE             DCAST_RULE_MASK(DCAST_BIT_SET_TO_TUPLE)
#define DCAST_R_ITER_TO_TUPLE            DCAST_RULE_MASK(DCAST_BIT_ITER_TO_TUPLE)
#define DCAST_R_STR_TO_TUPLE             DCAST_RULE_MASK(DCAST_BIT_STR_TO_TUPLE)
#define DCAST_R_SET_TO_FROZENSET         DCAST_RULE_MASK(DCAST_BIT_SET_TO_FROZENSET)
#define DCAST_R_FROZENSET_TO_SET         DCAST_RULE_MASK(DCAST_BIT_FROZENSET_TO_SET)
#define DCAST_R_SEQ_TO_SET               DCAST_RULE_MASK(DCAST_BIT_SEQ_TO_SET)
#define DCAST_R_ITER_TO_SET              DCAST_RULE_MASK(DCAST_BIT_ITER_TO_SET)
#define DCAST_R_STR_TO_SET               DCAST_RULE_MASK(DCAST_BIT_STR_TO_SET)
#define DCAST_R_MAP_TO_DICT              DCAST_RULE_MASK(DCAST_BIT_MAP_TO_DICT)
#define DCAST_R_ITER_TO_DICT             DCAST_RULE_MASK(DCAST_BIT_ITER_TO_DICT)
#define DCAST_R_DATACLASS_TO_DICT        DCAST_RULE_MASK(DCAST_BIT_DATACLASS_TO_DICT)
#define DCAST_R_NAMEDTUPLE_TO_DICT       DCAST_RULE_MASK(DCAST_BIT_NAMEDTUPLE_TO_DICT)
#define DCAST_R_MAP_TO_DATACLASS         DCAST_RULE_MASK(DCAST_BIT_MAP_TO_DATACLASS)
#define DCAST_R_SEQ_TO_DATACLASS         DCAST_RULE_MASK(DCAST_BIT_SEQ_TO_DATACLASS)
#define DCAST_R_ITER_TO_DATACLASS        DCAST_RULE_MASK(DCAST_BIT_ITER_TO_DATACLASS)
#define DCAST_R_VALUE_TO_ENUM            DCAST_RULE_MASK(DCAST_BIT_VALUE_TO_ENUM)
#define DCAST_R_NAME_TO_ENUM             DCAST_RULE_MASK(DCAST_BIT_NAME_TO_ENUM)
#define DCAST_R_ENUM_TO_VALUE            DCAST_RULE_MASK(DCAST_BIT_ENUM_TO_VALUE)
#define DCAST_R_MAP_TO_NAMEDTUPLE        DCAST_RULE_MASK(DCAST_BIT_MAP_TO_NAMEDTUPLE)
#define DCAST_R_SEQ_TO_NAMEDTUPLE        DCAST_RULE_MASK(DCAST_BIT_SEQ_TO_NAMEDTUPLE)
#define DCAST_R_ITER_TO_NAMEDTUPLE       DCAST_RULE_MASK(DCAST_BIT_ITER_TO_NAMEDTUPLE)
#define DCAST_R_IGNORE_EXTRA_KEYS        DCAST_RULE_MASK(DCAST_BIT_IGNORE_EXTRA_KEYS)
#define DCAST_R_INT_TO_DECIMAL           DCAST_RULE_MASK(DCAST_BIT_INT_TO_DECIMAL)
#define DCAST_R_STR_TO_DECIMAL           DCAST_RULE_MASK(DCAST_BIT_STR_TO_DECIMAL)
#define DCAST_R_FLOAT_TO_DECIMAL         DCAST_RULE_MASK(DCAST_BIT_FLOAT_TO_DECIMAL)
#define DCAST_R_BOOL_TO_DECIMAL          DCAST_RULE_MASK(DCAST_BIT_BOOL_TO_DECIMAL)
#define DCAST_R_STR_TO_UUID              DCAST_RULE_MASK(DCAST_BIT_STR_TO_UUID)
#define DCAST_R_BYTES_TO_UUID            DCAST_RULE_MASK(DCAST_BIT_BYTES_TO_UUID)
#define DCAST_R_INT_TO_UUID              DCAST_RULE_MASK(DCAST_BIT_INT_TO_UUID)
#define DCAST_R_STR_TO_PATH              DCAST_RULE_MASK(DCAST_BIT_STR_TO_PATH)
#define DCAST_R_BYTES_TO_PATH            DCAST_RULE_MASK(DCAST_BIT_BYTES_TO_PATH)
#define DCAST_R_STR_TO_DATETIME          DCAST_RULE_MASK(DCAST_BIT_STR_TO_DATETIME)
#define DCAST_R_DATE_TO_DATETIME         DCAST_RULE_MASK(DCAST_BIT_DATE_TO_DATETIME)
#define DCAST_R_TIMESTAMP_TO_DATETIME    DCAST_RULE_MASK(DCAST_BIT_TIMESTAMP_TO_DATETIME)
#define DCAST_R_DATETIME_TO_TIMESTAMP    DCAST_RULE_MASK(DCAST_BIT_DATETIME_TO_TIMESTAMP)
#define DCAST_R_STR_TO_DATE              DCAST_RULE_MASK(DCAST_BIT_STR_TO_DATE)
#define DCAST_R_DATETIME_TO_DATE         DCAST_RULE_MASK(DCAST_BIT_DATETIME_TO_DATE)
#define DCAST_R_STR_TO_TIME              DCAST_RULE_MASK(DCAST_BIT_STR_TO_TIME)
#define DCAST_R_DATETIME_TO_TIME         DCAST_RULE_MASK(DCAST_BIT_DATETIME_TO_TIME)
#define DCAST_R_NUMERIC_TO_TIMEDELTA     DCAST_RULE_MASK(DCAST_BIT_NUMERIC_TO_TIMEDELTA)
#define DCAST_R_STR_TO_TIMEDELTA         DCAST_RULE_MASK(DCAST_BIT_STR_TO_TIMEDELTA)
#define DCAST_R_TIMEDELTA_TO_FLOAT       DCAST_RULE_MASK(DCAST_BIT_TIMEDELTA_TO_FLOAT)
#define DCAST_R_TIMESTAMP_LOCAL_TIME     DCAST_RULE_MASK(DCAST_BIT_TIMESTAMP_LOCAL_TIME)

#define DCAST_BASIC_RULE_LIST(X) \
    X(INT_TO_BOOL)               \
    X(STR_TO_BOOL)               \
    X(FLOAT_TO_INT_EXACT)        \
    X(DECIMAL_TO_INT_EXACT)      \
    X(STR_TO_INT)                \
    X(INT_TO_FLOAT)              \
    X(STR_TO_FLOAT)              \
    X(NUMERIC_TO_COMPLEX)        \
    X(STR_TO_COMPLEX)            \
    X(BYTES_TO_STR)              \
    X(UUID_TO_STR)               \
    X(PATH_TO_STR)               \
    X(DATETIME_TO_STR)           \
    X(DATE_TO_STR)               \
    X(TIME_TO_STR)               \
    X(BYTEARRAY_TO_BYTES)        \
    X(MEMORYVIEW_TO_BYTES)       \
    X(STR_TO_BYTES)              \
    X(UUID_TO_BYTES)             \
    X(BYTES_TO_BYTEARRAY)        \
    X(MEMORYVIEW_TO_BYTEARRAY)   \
    X(STR_TO_BYTEARRAY)          \
    X(TUPLE_TO_LIST)             \
    X(LIST_TO_TUPLE)             \
    X(SET_TO_FROZENSET)              \
    X(FROZENSET_TO_SET)              \
    X(SEQ_TO_SET)                \
    X(MAP_TO_DICT)               \
    X(MAP_TO_DATACLASS)          \
    X(SEQ_TO_DATACLASS)          \
    X(VALUE_TO_ENUM)             \
    X(ENUM_TO_VALUE)             \
    X(MAP_TO_NAMEDTUPLE)         \
    X(SEQ_TO_NAMEDTUPLE)         \
    X(INT_TO_DECIMAL)            \
    X(STR_TO_DECIMAL)            \
    X(STR_TO_UUID)               \
    X(BYTES_TO_UUID)             \
    X(STR_TO_PATH)               \
    X(BYTES_TO_PATH)             \
    X(STR_TO_DATETIME)           \
    X(STR_TO_DATE)               \
    X(STR_TO_TIME)               \
    X(NUMERIC_TO_TIMEDELTA)      \
    X(STR_TO_TIMEDELTA)

#define DCAST_EXTENDED_ONLY_RULE_LIST(X) \
    X(BOOL_TO_INT)               \
    X(BOOL_TO_FLOAT)             \
    X(DECIMAL_TO_FLOAT)          \
    X(BOOL_TO_COMPLEX)           \
    X(NUMERIC_TO_STR)            \
    X(BOOL_TO_STR)               \
    X(SET_TO_LIST)               \
    X(ITER_TO_LIST)              \
    X(SET_TO_TUPLE)              \
    X(ITER_TO_TUPLE)             \
    X(ITER_TO_SET)               \
    X(ITER_TO_DICT)              \
    X(DATACLASS_TO_DICT)         \
    X(NAMEDTUPLE_TO_DICT)        \
    X(ITER_TO_DATACLASS)         \
    X(NAME_TO_ENUM)              \
    X(ITER_TO_NAMEDTUPLE)        \
    X(FLOAT_TO_DECIMAL)          \
    X(BOOL_TO_DECIMAL)           \
    X(INT_TO_UUID)               \
    X(DATE_TO_DATETIME)          \
    X(TIMESTAMP_TO_DATETIME)     \
    X(DATETIME_TO_TIMESTAMP)     \
    X(TIMEDELTA_TO_FLOAT)

#define DCAST_UNSAFE_RULE_LIST(X) \
    X(ANY_TO_BOOL)               \
    X(FLOAT_TO_INT_TRUNC)        \
    X(DECIMAL_TO_INT_TRUNC)      \
    X(ANY_TO_STR)                \
    X(STR_TO_LIST)               \
    X(STR_TO_TUPLE)              \
    X(STR_TO_SET)                \
    X(DATETIME_TO_DATE)          \
    X(DATETIME_TO_TIME)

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

#define DCAST_RULES_VALID_LO \
    ((DCAST_RULE_COUNT) >= 64 ? ~0ULL : ((1ULL << ((DCAST_RULE_COUNT) & 63)) - 1ULL))
#define DCAST_RULES_VALID_HI \
    ((DCAST_RULE_COUNT) <= 64 ? 0ULL : \
     ((DCAST_RULE_COUNT) == 128 ? ~0ULL : ((1ULL << ((DCAST_RULE_COUNT) & 63)) - 1ULL)))
#define DCAST_RULES_VALID ((DcastRules){ DCAST_RULES_VALID_LO, DCAST_RULES_VALID_HI })

/* ALL includes every coercion rule and permissive policy, excluding behavioral mode flags. */
#define DCAST_RULES_ALL_LO (DCAST_RULES_VALID_LO & ~DCAST_BIT_LO(DCAST_BIT_TIMESTAMP_LOCAL_TIME))
#define DCAST_RULES_ALL_HI (DCAST_RULES_VALID_HI & ~DCAST_BIT_HI(DCAST_BIT_TIMESTAMP_LOCAL_TIME))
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
