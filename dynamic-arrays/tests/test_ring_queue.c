#include "ring_queue.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>

static void test_create_destroy(void) {
    ring_queue *q = ring_queue_create();
    ASSERT(q != NULL);
    ASSERT(ring_queue_empty(q));
    ASSERT(ring_queue_size(q) == 0);
    ring_queue_destroy(q);
}

static void test_fifo_order(void) {
    ring_queue *q = ring_queue_create();
    for (int i = 0; i < 100; i++) ring_queue_push_back(q, i);
    for (int i = 0; i < 100; i++) {
        ASSERT(ring_queue_front(q) == i);
        ASSERT(ring_queue_pop_front(q) == i);
    }
    ASSERT(ring_queue_empty(q));
    ring_queue_destroy(q);
}

static void test_wrap_around(void) {
    // Fill, partially drain, refill — exercises head wrapping the buffer.
    ring_queue *q = ring_queue_create();
    for (int i = 0; i < 8; i++) ring_queue_push_back(q, i);
    // Pop 5, then push another 5. The second push wraps head/tail.
    for (int i = 0; i < 5; i++) {
        ASSERT(ring_queue_pop_front(q) == i);
    }
    // At this point: size=3, buffer holds {5,6,7} from position 5 onward.
    for (int i = 8; i < 13; i++) ring_queue_push_back(q, i);
    // Size must be 8 and FIFO order must start at 5.
    ASSERT(ring_queue_size(q) == 8);
    for (int i = 5; i < 13; i++) {
        ASSERT(ring_queue_pop_front(q) == i);
    }
    ASSERT(ring_queue_empty(q));
    ring_queue_destroy(q);
}

static void test_resize_while_wrapped(void) {
    // The tricky case: a queue that has wrapped head >0 into the current
    // buffer gets filled to capacity, triggering resize. The unwrap step in
    // ring_grow must produce the correct logical order.
    ring_queue *q = ring_queue_create();
    // Grow to a known power-of-two capacity first.
    for (int i = 0; i < 8; i++) ring_queue_push_back(q, i);
    ASSERT(ring_queue_capacity(q) == 8);
    // Pop 4 -> head = 4, size = 4.
    for (int i = 0; i < 4; i++) (void)ring_queue_pop_front(q);
    // Push 8 more -> size = 12, must resize past 8.
    for (int i = 100; i < 108; i++) ring_queue_push_back(q, i);
    ASSERT(ring_queue_size(q) == 12);
    ASSERT(ring_queue_capacity(q) >= 16);
    // Check logical order: 4, 5, 6, 7, 100, 101, ..., 107.
    int expected[12] = {4, 5, 6, 7, 100, 101, 102, 103, 104, 105, 106, 107};
    for (int i = 0; i < 12; i++) {
        ASSERT(ring_queue_pop_front(q) == expected[i]);
    }
    ring_queue_destroy(q);
}

static void test_deque_operations(void) {
    ring_queue *q = ring_queue_create();
    ring_queue_push_back(q, 2);   // [2]
    ring_queue_push_back(q, 3);   // [2, 3]
    ring_queue_push_front(q, 1);  // [1, 2, 3]
    ring_queue_push_front(q, 0);  // [0, 1, 2, 3]
    ring_queue_push_back(q, 4);   // [0, 1, 2, 3, 4]
    ASSERT(ring_queue_size(q) == 5);
    ASSERT(ring_queue_front(q) == 0);
    ASSERT(ring_queue_back(q) == 4);
    ASSERT(ring_queue_pop_back(q) == 4);
    ASSERT(ring_queue_pop_front(q) == 0);
    ASSERT(ring_queue_pop_back(q) == 3);
    ASSERT(ring_queue_pop_front(q) == 1);
    ASSERT(ring_queue_pop_front(q) == 2);
    ASSERT(ring_queue_empty(q));
    ring_queue_destroy(q);
}

static void test_stress_random_ops(void) {
    // Shadow the ring queue with a large plain-int circular buffer and
    // verify every operation matches.
    ring_queue *q = ring_queue_create();
    enum { CAP = 40000 };
    int shadow[CAP];
    size_t head = 0, size = 0;
    unsigned long long rng = 0xDEADBEEFull;
    for (int step = 0; step < 100000; step++) {
        unsigned long long r = xs_next(&rng);
        int op = (int)(r & 0x7);
        // Bias slightly toward pushes so size oscillates around ~5k.
        if (size < CAP && (size == 0 || op < 5)) {
            int v = (int)((r >> 3) & 0xFFFFF);
            if (op & 1) {
                ring_queue_push_back(q, v);
                shadow[(head + size) % CAP] = v;
            } else {
                ring_queue_push_front(q, v);
                head = (head + CAP - 1) % CAP;
                shadow[head] = v;
            }
            size++;
        } else if (size > 0) {
            if (op & 1) {
                int expected = shadow[head];
                ASSERT(ring_queue_pop_front(q) == expected);
                head = (head + 1) % CAP;
                size--;
            } else {
                int expected = shadow[(head + size - 1) % CAP];
                ASSERT(ring_queue_pop_back(q) == expected);
                size--;
            }
        }
        ASSERT(ring_queue_size(q) == size);
    }
    ring_queue_destroy(q);
}

int main(void) {
    printf("test_ring_queue:\n");
    RUN(test_create_destroy);
    RUN(test_fifo_order);
    RUN(test_wrap_around);
    RUN(test_resize_while_wrapped);
    RUN(test_deque_operations);
    RUN(test_stress_random_ops);
    printf("  OK\n");
    return 0;
}
