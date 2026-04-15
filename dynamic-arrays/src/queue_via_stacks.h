#ifndef QUEUE_VIA_STACKS_H
#define QUEUE_VIA_STACKS_H

#include <stdbool.h>
#include <stddef.h>

// A FIFO queue built from two LIFO stacks. Pedagogically important because
// the amortized analysis is NOT the geometric-doubling argument used by
// darray and ring_queue: it is an aggregate / per-element charging argument.
// Each element is pushed onto the "in" stack, moved once to the "out" stack,
// and popped once — at most three pointer-style operations per element, so
// the total work over N operations is ≤ 3N and amortized cost per op is O(1)
// despite individual dequeues that cost up to O(n) in the worst case.
//
// See README section "Queue via two stacks" for the derivation.

typedef struct qstacks qstacks;

qstacks *qstacks_create(void);
void     qstacks_destroy(qstacks *q);

void     qstacks_enqueue(qstacks *q, int value);
int      qstacks_dequeue(qstacks *q);

size_t   qstacks_size(const qstacks *q);
bool     qstacks_empty(const qstacks *q);

#endif
