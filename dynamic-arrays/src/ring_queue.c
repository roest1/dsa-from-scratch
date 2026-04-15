#include "ring_queue.h"

#include <stdlib.h>
#include <string.h>

#define RING_INIT_CAP ((size_t)8)

struct ring_queue {
    int    *data;
    size_t  capacity;   // power of two when > 0
    size_t  size;
    size_t  head;       // index of the front element (if size > 0)
    size_t  resizes;
};

static size_t ring_mask(const ring_queue *q) { return q->capacity - 1; }

static void ring_grow(ring_queue *q) {
    size_t new_cap = q->capacity == 0 ? RING_INIT_CAP : q->capacity * 2;
    int   *new_data = malloc(new_cap * sizeof(int));
    if (!new_data) abort();
    // Unwrap: copy in logical order so new_data[0] holds the current front.
    // This is the step that makes index math on the new buffer start from 0
    // and keeps the wrap-around invariant simple.
    for (size_t i = 0; i < q->size; i++) {
        new_data[i] = q->data[(q->head + i) & (q->capacity ? q->capacity - 1 : 0)];
    }
    free(q->data);
    q->data     = new_data;
    q->capacity = new_cap;
    q->head     = 0;
    q->resizes++;
}

ring_queue *ring_queue_create(void) {
    ring_queue *q = calloc(1, sizeof(*q));
    if (!q) abort();
    return q;
}

void ring_queue_destroy(ring_queue *q) {
    if (!q) return;
    free(q->data);
    free(q);
}

void ring_queue_push_back(ring_queue *q, int value) {
    if (q->size == q->capacity) ring_grow(q);
    size_t tail = (q->head + q->size) & ring_mask(q);
    q->data[tail] = value;
    q->size++;
}

void ring_queue_push_front(ring_queue *q, int value) {
    if (q->size == q->capacity) ring_grow(q);
    q->head = (q->head + q->capacity - 1) & ring_mask(q);
    q->data[q->head] = value;
    q->size++;
}

int ring_queue_pop_front(ring_queue *q) {
    int v = q->data[q->head];
    q->head = (q->head + 1) & ring_mask(q);
    q->size--;
    return v;
}

int ring_queue_pop_back(ring_queue *q) {
    size_t tail = (q->head + q->size - 1) & ring_mask(q);
    q->size--;
    return q->data[tail];
}

int ring_queue_front(const ring_queue *q) {
    return q->data[q->head];
}

int ring_queue_back(const ring_queue *q) {
    size_t tail = (q->head + q->size - 1) & (q->capacity - 1);
    return q->data[tail];
}

size_t ring_queue_size(const ring_queue *q)     { return q->size; }
size_t ring_queue_capacity(const ring_queue *q) { return q->capacity; }
bool   ring_queue_empty(const ring_queue *q)    { return q->size == 0; }
size_t ring_queue_num_resizes(const ring_queue *q) { return q->resizes; }
