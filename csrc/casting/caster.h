/* Immutable C-level Caster type storing a compiled DcastRules bitmask. */
#ifndef DCAST_CASTER_H
#define DCAST_CASTER_H

#include <Python.h>

#include "rules.h"

typedef struct {
    PyObject_HEAD
    DcastRules rules;
} DcastCaster;

extern PyObject *DcastCaster_Type;

int dcast_caster_init(PyObject *module);

#endif /* DCAST_CASTER_H */
