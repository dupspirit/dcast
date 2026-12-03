/* Casting and dataclass construction routines. */
#ifndef DCAST_DATACAST_H
#define DCAST_DATACAST_H

#include <Python.h>

#include "spec.h"

/* Returns a new reference on success, or NULL with ValidationError/exception set. */
PyObject *dcast_datacast_spec(PyObject *value, const DcastSpec *spec, int strict);

PyObject *dcast_py_datacast(PyObject *self, PyObject *args, PyObject *kwargs);

#endif /* DCAST_DATACAST_H */
