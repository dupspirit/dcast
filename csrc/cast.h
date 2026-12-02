/* Casting and dataclass construction routines. */
#ifndef DCAST_CAST_H
#define DCAST_CAST_H

#include <Python.h>

#include "spec.h"

/* Returns a new reference on success, or NULL with ValidationError/exception set. */
PyObject *dcast_cast_spec(PyObject *value, const DcastSpec *spec, int strict);

PyObject *dcast_py_cast(PyObject *self, PyObject *args, PyObject *kwargs);

#endif /* DCAST_CAST_H */
