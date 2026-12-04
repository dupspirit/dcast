/* Unwind-only validation error and path tracking. */
#ifndef DCAST_ERROR_H
#define DCAST_ERROR_H

#include <Python.h>

#include "spec.h"

#define DCAST_ERROR_INLINE_CAP 16

typedef enum {
    DCAST_PATH_INDEX,
    DCAST_PATH_KEY,
    DCAST_PATH_DICT_KEY,
    DCAST_PATH_FIELD,
    DCAST_PATH_SET_ITEM,
} DcastPathKind;

typedef struct {
    DcastPathKind kind;
    Py_ssize_t index;
    PyObject *obj;
} DcastPathStep;

typedef struct {
    int failed;
    const char *expected;
    PyObject *expected_obj;
    PyObject *message;
    PyObject *value;

    DcastPathStep inline_steps[DCAST_ERROR_INLINE_CAP];
    DcastPathStep *steps;
    Py_ssize_t depth;
    Py_ssize_t capacity;
} DcastError;

static inline void
dcast_err_init(DcastError *err)
{
    err->failed = 0;
    err->expected = NULL;
    err->expected_obj = NULL;
    err->message = NULL;
    err->value = NULL;
    err->steps = err->inline_steps;
    err->depth = 0;
    err->capacity = DCAST_ERROR_INLINE_CAP;
}

void dcast_err_clear(DcastError *err);

/* Leaf error recorders (no-op when err == NULL). */
void dcast_err_set_type(DcastError *err, const char *expected, PyObject *value);
void dcast_err_set_spec(DcastError *err, const DcastSpec *spec, PyObject *value);
void dcast_err_set_msg(DcastError *err, const char *fmt, ...);

/* Unwind path step pushers (no-op when err == NULL or !err->failed). */
void dcast_err_push_index(DcastError *err, Py_ssize_t index);
void dcast_err_push_key(DcastError *err, PyObject *key);
void dcast_err_push_dict_key(DcastError *err, PyObject *key);
void dcast_err_push_field(DcastError *err, PyObject *field_name);
void dcast_err_push_set_item(DcastError *err);

/* Format and set DcastValidationError from err. */
void dcast_err_raise(DcastError *err);

#endif /* DCAST_ERROR_H */
