/* Casting and dataclass construction routines. */
#ifndef DCAST_CAST_H
#define DCAST_CAST_H

#include <Python.h>

#include "error.h"
#include "rules.h"
#include "spec.h"

static inline int
dcast_is_bool(PyObject *obj)
{
    return obj == Py_True || obj == Py_False;
}

PyObject *dcast_call_kwargs(PyObject *cls, PyObject *kwargs);

int dcast_cast_init(void);

/* Returns a new reference on success, or NULL on failure.
 * On validation failure, records into err (if non-NULL) with no Python
 * exception set; on unexpected errors, leaves a Python exception set. */
PyObject *dcast_cast_spec(PyObject *obj, const DcastSpec *spec,
                          DcastRules rules, DcastError *err);

/* Cast obj to spec under rules, eagerly validating optional default_val. */
PyObject *dcast_cast_with_default(PyObject *obj, const DcastSpec *spec,
                                  DcastRules rules, PyObject *default_val);

PyObject *dcast_py_cast(PyObject *self, PyObject *args, PyObject *kwargs);

#endif /* DCAST_CAST_H */
