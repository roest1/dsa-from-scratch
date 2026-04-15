#ifndef RING_QUEUE_H
#define RING_QUEUE_H

#include <stdbool.h>
#include <stddef.h>

// A FIFO queue / deque implemented as a circular buffer on top of a
// power-of-two-sized array. Both ends are O(1) amortized — resize uses the
// same geometric-doubling argument as darray, and on resize the buffer is
// "unwrapped" so the new capacity starts with head=0.
//
// The power-of-two capacity lets index math use (idx & (cap - 1)) instead of
// modulo, which is a measurable win in the benchmark.

typedef struct ring_queue ring_queue;

ring_queue *ring_queue_create(void);
void        ring_queue_destroy(ring_queue *q);

// FIFO interface.
void ring_queue_push_back(ring_queue *q, int value);
int  ring_queue_pop_front(ring_queue *q);
int  ring_queue_front(const ring_queue *q);
int  ring_queue_back(const ring_queue *q);

// Deque interface — the same structure gives O(1) amortized at both ends.
void ring_queue_push_front(ring_queue *q, int value);
int  ring_queue_pop_back(ring_queue *q);

size_t ring_queue_size(const ring_queue *q);
size_t ring_queue_capacity(const ring_queue *q);
bool   ring_queue_empty(const ring_queue *q);

// Test / benchmark hook.
size_t ring_queue_num_resizes(const ring_queue *q);

#endif
