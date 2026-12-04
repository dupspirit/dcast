/* Validation routines. */
#ifndef DCAST_VALIDATE_H
#define DCAST_VALIDATE_H

#include <Python.h>

#include "rules.h"
#include "spec.h"

/* Returns 1 if value matches one of the Literal choices (exact type + eq), 0 if not, -1 on error. */
int dcast_literal_matches(PyObject *value, const DcastSpec *spec);

/* Returns 1 if valid, 0 if invalid, -1 on Python exception. */
int dcast_validate_spec(PyObject *value, const DcastSpec *spec, DcastRules rules);

PyObject *dcast_py_validate(PyObject *self, PyObject *args, PyObject *kwargs);

#endif /* DCAST_VALIDATE_H */
