/* Non-strict (strict=False) casting routines with coercion rules. */
#ifndef DCAST_DATACAST_LOOSE_H
#define DCAST_DATACAST_LOOSE_H

#include <Python.h>

#include "spec.h"

PyObject *dcast_cast_bool_loose(PyObject *value);
PyObject *dcast_cast_int_loose(PyObject *value);
PyObject *dcast_cast_float_loose(PyObject *value);
PyObject *dcast_cast_str_loose(PyObject *value);
PyObject *dcast_cast_bytes_loose(PyObject *value);
PyObject *dcast_cast_bytearray_loose(PyObject *value);
PyObject *dcast_cast_complex_loose(PyObject *value);
PyObject *dcast_cast_list_loose(PyObject *value, const DcastSpec *spec);
PyObject *dcast_cast_tuple_var_loose(PyObject *value, const DcastSpec *spec);
PyObject *dcast_cast_tuple_fixed_loose(PyObject *value, const DcastSpec *spec);
PyObject *dcast_cast_set_like_loose(PyObject *value, const DcastSpec *item_spec, int is_frozen);
PyObject *dcast_cast_union_loose(PyObject *value, const DcastSpec *spec);
PyObject *dcast_cast_dataclass_loose(PyObject *value, const DcastSpec *spec);

#endif /* DCAST_DATACAST_LOOSE_H */
