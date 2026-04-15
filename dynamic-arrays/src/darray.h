#ifndef DARRAY_H
#define DARRAY_H

#include <stdbool.h>
#include <stddef.h>

typedef struct darray darray;

// Lifetime.
darray *darray_create(void);
darray *darray_create_with_capacity(size_t initial_capacity);
void    darray_destroy(darray *a);

// Core operations.
// push is amortized O(1) under a constant growth factor > 1.
// pop is O(1); caller must ensure !empty.
void darray_push(darray *a, int value);
int  darray_pop(darray *a);

// Indexing. Unchecked in release — the invariants tests exercise bounds.
int  darray_get(const darray *a, size_t i);
void darray_set(darray *a, size_t i, int value);

// Observers.
size_t darray_size(const darray *a);
size_t darray_capacity(const darray *a);
bool   darray_empty(const darray *a);

// Capacity control.
void darray_reserve(darray *a, size_t new_capacity);
void darray_shrink_to_fit(darray *a);

// Policy knobs exercised by the benchmark.
// Default growth factor is 2.0. Must be strictly > 1.
void darray_set_growth_factor(darray *a, double factor);

// Default shrink threshold is 0.25. When size / capacity < threshold after a
// pop, capacity is halved. Setting this to 0.0 disables shrink-on-pop.
void darray_set_shrink_threshold(darray *a, double threshold);

// Test / benchmark hook: number of resize operations performed on this array
// since creation (growth or shrink). Zero after darray_create, increments by
// one on every buffer reallocation.
size_t darray_num_resizes(const darray *a);

#endif
