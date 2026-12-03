/* Casting and dataclass construction routines. */
#ifndef DCAST_DATACAST_H
#define DCAST_DATACAST_H

#include <Python.h>

#include "spec.h"

static inline int
dcast_is_bool(PyObject *obj)
{
    return obj == Py_True || obj == Py_False;
}

void dcast_set_validation_error(const char *expected, PyObject *value);
PyObject *dcast_call_dataclass(PyObject *cls, PyObject *kwargs);

/* Returns a new reference on success, or NULL with ValidationError/exception set. */
PyObject *dcast_datacast_strict(PyObject *value, const DcastSpec *spec);
PyObject *dcast_datacast_loose(PyObject *value, const DcastSpec *spec);
PyObject *dcast_datacast_spec(PyObject *value, const DcastSpec *spec, int strict);

PyObject *dcast_py_datacast(PyObject *self, PyObject *args, PyObject *kwargs);

#endif /* DCAST_DATACAST_H */
