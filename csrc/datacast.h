/* Casting and dataclass construction routines. */
#ifndef DCAST_DATACAST_H
#define DCAST_DATACAST_H

#include <Python.h>

#include "error.h"
#include "rules.h"
#include "spec.h"

static inline int
dcast_is_bool(PyObject *obj)
{
    return obj == Py_True || obj == Py_False;
}

PyObject *dcast_call_dataclass(PyObject *cls, PyObject *kwargs);

/* Returns a new reference on success, or NULL on failure.
 * On validation failure, records into err (if non-NULL) with no Python
 * exception set; on unexpected errors, leaves a Python exception set. */
PyObject *dcast_datacast_spec(PyObject *value, const DcastSpec *spec,
                              DcastRules rules, DcastError *err);

/* Cast value to spec under rules, eagerly validating optional default_val. */
PyObject *dcast_cast_with_default(PyObject *value, const DcastSpec *spec,
                                  DcastRules rules, PyObject *default_val);

PyObject *dcast_py_datacast(PyObject *self, PyObject *args, PyObject *kwargs);

#endif /* DCAST_DATACAST_H */
