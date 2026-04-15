#include "queue_via_stacks.h"
#include "ring_queue.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>

static void test_create_destroy(void) {
    qstacks *q = qstacks_create();
    ASSERT(q != NULL);
    ASSERT(qstacks_empty(q));
    ASSERT(qstacks_size(q) == 0);
    qstacks_destroy(q);
}

static void test_fifo_order(void) {
    qstacks *q = qstacks_create();
    for (int i = 0; i < 100; i++) qstacks_enqueue(q, i);
    for (int i = 0; i < 100; i++) {
        ASSERT(qstacks_dequeue(q) == i);
    }
    ASSERT(qstacks_empty(q));
    qstacks_destroy(q);
}

static void test_interleaved(void) {
    qstacks *q = qstacks_create();
    qstacks_enqueue(q, 1);
    qstacks_enqueue(q, 2);
    ASSERT(qstacks_dequeue(q) == 1);
    qstacks_enqueue(q, 3);
    qstacks_enqueue(q, 4);
    ASSERT(qstacks_dequeue(q) == 2);
    ASSERT(qstacks_dequeue(q) == 3);
    qstacks_enqueue(q, 5);
    ASSERT(qstacks_dequeue(q) == 4);
    ASSERT(qstacks_dequeue(q) == 5);
    ASSERT(qstacks_empty(q));
    qstacks_destroy(q);
}

static void test_matches_ring_queue_randomized(void) {
    qstacks    *q  = qstacks_create();
    ring_queue *rq = ring_queue_create();
    unsigned long long rng = 0xFEEDFACEull;
    for (int step = 0; step < 100000; step++) {
        unsigned long long r = xs_next(&rng);
        if (qstacks_empty(q) || (r & 0x3) != 0) {
            int v = (int)(r & 0xFFFFF);
            qstacks_enqueue(q, v);
            ring_queue_push_back(rq, v);
        } else {
            int a = qstacks_dequeue(q);
            int b = ring_queue_pop_front(rq);
            ASSERT(a == b);
        }
        ASSERT(qstacks_size(q) == ring_queue_size(rq));
    }
    qstacks_destroy(q);
    ring_queue_destroy(rq);
}

int main(void) {
    printf("test_qstacks:\n");
    RUN(test_create_destroy);
    RUN(test_fifo_order);
    RUN(test_interleaved);
    RUN(test_matches_ring_queue_randomized);
    printf("  OK\n");
    return 0;
}
