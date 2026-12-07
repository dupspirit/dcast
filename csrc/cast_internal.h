/* Internal shared declarations across csrc/cast*.c modules. */
#ifndef DCAST_CAST_INTERNAL_H
#define DCAST_CAST_INTERNAL_H

#include "cast.h"

extern PyObject *dcast_str_decimal_mod;
extern PyObject *dcast_str_Decimal_cls;
extern PyObject *dcast_str_uuid_mod;
extern PyObject *dcast_str_UUID_cls;
extern PyObject *dcast_str_datetime_mod;
extern PyObject *dcast_str_datetime_cls;

int dcast_is_stdlib_instance(PyObject *obj, PyObject *mod_key, PyObject *cls_key);
int dcast_decimal_is_finite(PyObject *obj);
PyObject *dcast_decimal_to_finite_float(PyObject *obj);
PyObject *dcast_get_generic_iter(PyObject *obj);

/* Primitives (cast_primitives.c) */
PyObject *dcast_cast_bool(PyObject *obj, DcastRules rules, DcastError *err);
PyObject *dcast_cast_int(PyObject *obj, DcastRules rules, DcastError *err);
PyObject *dcast_cast_float(PyObject *obj, DcastRules rules, DcastError *err);
PyObject *dcast_cast_complex(PyObject *obj, DcastRules rules, DcastError *err);
PyObject *dcast_cast_str(PyObject *obj, DcastRules rules, DcastError *err);
PyObject *dcast_cast_bytes(PyObject *obj, DcastRules rules, DcastError *err);
PyObject *dcast_cast_bytearray(PyObject *obj, DcastRules rules, DcastError *err);

/* Collections (cast_collections.c) */
PyObject *dcast_cast_list(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);
PyObject *dcast_cast_tuple_var(PyObject *obj, const DcastSpec *spec,
                               DcastRules rules, DcastError *err);
PyObject *dcast_cast_tuple_fixed(PyObject *obj, const DcastSpec *spec,
                                 DcastRules rules, DcastError *err);
PyObject *dcast_cast_set_like(PyObject *obj, const DcastSpec *item_spec,
                              int is_frozen, DcastRules rules, DcastError *err);
PyObject *dcast_cast_dict(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);

/* Composite types (cast_composite.c) */
PyObject *dcast_cast_union(PyObject *obj, const DcastSpec *spec,
                           DcastRules rules, DcastError *err);
PyObject *dcast_cast_dataclass(PyObject *obj, const DcastSpec *spec,
                               DcastRules rules, DcastError *err);
PyObject *dcast_cast_literal(PyObject *obj, const DcastSpec *spec, DcastError *err);
PyObject *dcast_cast_enum(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);
PyObject *dcast_cast_typeddict(PyObject *obj, const DcastSpec *spec,
                               DcastRules rules, DcastError *err);
PyObject *dcast_cast_namedtuple(PyObject *obj, const DcastSpec *spec,
                                DcastRules rules, DcastError *err);

/* Stdlib primitives (cast_stdlib.c) */
PyObject *dcast_cast_decimal(PyObject *obj, const DcastSpec *spec,
                             DcastRules rules, DcastError *err);
PyObject *dcast_cast_uuid(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);
PyObject *dcast_cast_path(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);
PyObject *dcast_cast_datetime(PyObject *obj, const DcastSpec *spec,
                              DcastRules rules, DcastError *err);
PyObject *dcast_cast_date(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);
PyObject *dcast_cast_time(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);
PyObject *dcast_cast_timedelta(PyObject *obj, const DcastSpec *spec,
                               DcastRules rules, DcastError *err);

#endif /* DCAST_CAST_INTERNAL_H */
