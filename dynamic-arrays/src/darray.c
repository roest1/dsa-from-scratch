#include "darray.h"

#include <stdlib.h>
#include <string.h>

// Initial capacity used the first time an empty darray has to grow.
#define DARRAY_INIT_CAP ((size_t)8)

struct darray {
    int    *data;
    size_t  size;
    size_t  capacity;
    double  growth_factor;
    double  shrink_threshold;
    size_t  resizes;
};

static void darray_resize_to(darray *a, size_t new_capacity) {
    if (new_capacity == a->capacity) return;
    if (new_capacity == 0) {
        free(a->data);
        a->data     = NULL;
        a->capacity = 0;
        a->resizes++;
        return;
    }
    int *new_data = realloc(a->data, new_capacity * sizeof(int));
    if (!new_data) {
        // Allocation failure: preserve the old buffer. The public API uses
        // abort-on-OOM semantics to match the style of hash-table/heap; a
        // library version could bubble this up.
        abort();
    }
    a->data     = new_data;
    a->capacity = new_capacity;
    a->resizes++;
}

darray *darray_create(void) {
    return darray_create_with_capacity(0);
}

darray *darray_create_with_capacity(size_t initial_capacity) {
    darray *a = calloc(1, sizeof(*a));
    if (!a) abort();
    a->data             = NULL;
    a->size             = 0;
    a->capacity         = 0;
    a->growth_factor    = 2.0;
    a->shrink_threshold = 0.25;
    a->resizes          = 0;
    if (initial_capacity > 0) {
        a->data     = malloc(initial_capacity * sizeof(int));
        if (!a->data) abort();
        a->capacity = initial_capacity;
        // Reserve at construction time does not count as a resize: there was
        // no prior buffer to copy. This is what lets reserve-then-fill run
        // with zero growth events.
    }
    return a;
}

void darray_destroy(darray *a) {
    if (!a) return;
    free(a->data);
    free(a);
}

void darray_push(darray *a, int value) {
    if (a->size == a->capacity) {
        size_t new_cap;
        if (a->capacity == 0) {
            new_cap = DARRAY_INIT_CAP;
        } else {
            new_cap = (size_t)((double)a->capacity * a->growth_factor);
            // Guarantee strict growth even on tight factors (e.g. 1.1 with
            // capacity 1 would round down to 1).
            if (new_cap <= a->capacity) new_cap = a->capacity + 1;
        }
        darray_resize_to(a, new_cap);
    }
    a->data[a->size++] = value;
}

int darray_pop(darray *a) {
    // Precondition: !empty.
    int v = a->data[--a->size];
    // Shrink-on-pop: when the array drops below the shrink threshold, halve
    // capacity. Default threshold is 0.25 (the "quarter rule") which keeps
    // amortized pop O(1); see README for the halving-trap derivation.
    if (a->shrink_threshold > 0.0 && a->capacity > DARRAY_INIT_CAP &&
        (double)a->size < (double)a->capacity * a->shrink_threshold) {
        size_t new_cap = a->capacity / 2;
        if (new_cap < DARRAY_INIT_CAP) new_cap = DARRAY_INIT_CAP;
        if (new_cap < a->size) new_cap = a->size; // safety, unreachable
        darray_resize_to(a, new_cap);
    }
    return v;
}

int darray_get(const darray *a, size_t i) {
    return a->data[i];
}

void darray_set(darray *a, size_t i, int value) {
    a->data[i] = value;
}

size_t darray_size(const darray *a)     { return a->size; }
size_t darray_capacity(const darray *a) { return a->capacity; }
bool   darray_empty(const darray *a)    { return a->size == 0; }

void darray_reserve(darray *a, size_t new_capacity) {
    if (new_capacity <= a->capacity) return;
    darray_resize_to(a, new_capacity);
}

void darray_shrink_to_fit(darray *a) {
    if (a->capacity == a->size) return;
    darray_resize_to(a, a->size);
}

void darray_set_growth_factor(darray *a, double factor) {
    if (factor <= 1.0) factor = 2.0;
    a->growth_factor = factor;
}

void darray_set_shrink_threshold(darray *a, double threshold) {
    if (threshold < 0.0) threshold = 0.0;
    if (threshold > 0.5) threshold = 0.5;
    a->shrink_threshold = threshold;
}

size_t darray_num_resizes(const darray *a) { return a->resizes; }
