#include "queue_via_stacks.h"
#include "stack.h"

#include <stdlib.h>

struct qstacks {
    stack *in;   // receives newly-enqueued elements (top = most recent)
    stack *out;  // reversed view of some prefix of in (top = oldest)
};

qstacks *qstacks_create(void) {
    qstacks *q = malloc(sizeof(*q));
    if (!q) abort();
    q->in  = stack_create();
    q->out = stack_create();
    return q;
}

void qstacks_destroy(qstacks *q) {
    if (!q) return;
    stack_destroy(q->in);
    stack_destroy(q->out);
    free(q);
}

void qstacks_enqueue(qstacks *q, int value) {
    stack_push(q->in, value);
}

int qstacks_dequeue(qstacks *q) {
    // Precondition: !empty. If the "out" stack is empty, drain "in" into it.
    // The drain reverses the order so the oldest element ends on top of out,
    // which is exactly the FIFO front. Each element participates in at most
    // one drain during its lifetime, which is the hinge of the amortized
    // analysis.
    if (stack_empty(q->out)) {
        while (!stack_empty(q->in)) {
            stack_push(q->out, stack_pop(q->in));
        }
    }
    return stack_pop(q->out);
}

size_t qstacks_size(const qstacks *q) {
    return stack_size(q->in) + stack_size(q->out);
}

bool qstacks_empty(const qstacks *q) {
    return stack_empty(q->in) && stack_empty(q->out);
}
