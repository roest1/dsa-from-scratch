#include "darray.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>

static void test_empty_create_destroy(void) {
    darray *a = darray_create();
    ASSERT(a != NULL);
    ASSERT(darray_size(a) == 0);
    ASSERT(darray_capacity(a) == 0);
    ASSERT(darray_empty(a));
    ASSERT(darray_num_resizes(a) == 0);
    darray_destroy(a);
}

static void test_single_push_pop(void) {
    darray *a = darray_create();
    darray_push(a, 42);
    ASSERT(darray_size(a) == 1);
    ASSERT(!darray_empty(a));
    ASSERT(darray_get(a, 0) == 42);
    int v = darray_pop(a);
    ASSERT(v == 42);
    ASSERT(darray_size(a) == 0);
    ASSERT(darray_empty(a));
    darray_destroy(a);
}

static void test_push_1000_in_order(void) {
    darray *a = darray_create();
    for (int i = 0; i < 1000; i++) darray_push(a, i);
    ASSERT(darray_size(a) == 1000);
    for (size_t i = 0; i < 1000; i++) {
        ASSERT(darray_get(a, i) == (int)i);
    }
    darray_destroy(a);
}

static void test_set_overwrites(void) {
    darray *a = darray_create();
    for (int i = 0; i < 10; i++) darray_push(a, i);
    darray_set(a, 5, 99);
    ASSERT(darray_get(a, 5) == 99);
    ASSERT(darray_get(a, 4) == 4);
    ASSERT(darray_get(a, 6) == 6);
    darray_destroy(a);
}

static void test_resize_count_log_n(void) {
    // With growth factor 2 and initial capacity 8, pushing N elements
    // performs ceil(log2(N/8)) + 1 resizes in the worst case. For N=10000
    // that is ceil(log2(10000/8)) + 1 = ceil(log2(1250)) + 1 = 11 + 1 = 12.
    // The test asserts the count is at most 14 as a loose upper bound — the
    // point is that it is O(log N), not a linear-per-push count.
    darray *a = darray_create();
    for (int i = 0; i < 10000; i++) darray_push(a, i);
    size_t resizes = darray_num_resizes(a);
    ASSERT(resizes <= 14);
    // And it is meaningfully less than N — the whole point.
    ASSERT(resizes < 20);
    darray_destroy(a);
}

static void test_pop_all_and_shrink_to_fit(void) {
    darray *a = darray_create();
    for (int i = 0; i < 100; i++) darray_push(a, i);
    size_t cap_before = darray_capacity(a);
    // Disable automatic shrink-on-pop so we can isolate shrink_to_fit.
    darray_set_shrink_threshold(a, 0.0);
    while (!darray_empty(a)) (void)darray_pop(a);
    ASSERT(darray_capacity(a) == cap_before); // untouched without auto-shrink
    darray_shrink_to_fit(a);
    ASSERT(darray_capacity(a) == 0);
    darray_destroy(a);
}

static void test_reserve_prevents_growth(void) {
    darray *a = darray_create_with_capacity(1000);
    ASSERT(darray_capacity(a) == 1000);
    ASSERT(darray_num_resizes(a) == 0);
    for (int i = 0; i < 1000; i++) darray_push(a, i);
    // No growth should have happened during the fill.
    ASSERT(darray_num_resizes(a) == 0);
    darray_destroy(a);
}

static void test_growth_factor_1_5(void) {
    // Growth factor 1.5 still gives amortized O(1) pushes, but more resizes
    // than factor 2. Verify the count is still O(log N).
    darray *a = darray_create();
    darray_set_growth_factor(a, 1.5);
    for (int i = 0; i < 10000; i++) darray_push(a, i);
    size_t resizes = darray_num_resizes(a);
    ASSERT(resizes < 30);  // log_{1.5}(10000/8) ≈ 17.6
    // Verify contents are intact.
    for (size_t i = 0; i < 10000; i++) {
        ASSERT(darray_get(a, i) == (int)i);
    }
    darray_destroy(a);
}

static void test_shrink_on_pop_is_amortized(void) {
    // With the 25% rule, alternating push/pop at the growth boundary should
    // NOT thrash. Push 1000 and pop 750 — the array should settle at a
    // sensible capacity without every pop triggering a resize.
    darray *a = darray_create();
    for (int i = 0; i < 1000; i++) darray_push(a, i);
    size_t r_after_fill = darray_num_resizes(a);
    for (int i = 0; i < 750; i++) (void)darray_pop(a);
    size_t shrink_events = darray_num_resizes(a) - r_after_fill;
    // In the worst case there are at most log2(cap) shrinks, definitely not
    // 750. A correct implementation shrinks a handful of times at most.
    ASSERT(shrink_events <= 6);
    ASSERT(darray_size(a) == 250);
    // And contents are still correct.
    for (size_t i = 0; i < 250; i++) {
        ASSERT(darray_get(a, i) == (int)i);
    }
    darray_destroy(a);
}

static void test_stress_random_push_pop(void) {
    // Shadow the darray with a plain int array and verify LIFO for pop
    // sequences under a random schedule. 10^5 random operations with a 50/50
    // split keeps the shadow well within its static capacity.
    darray *a = darray_create();
    enum { SHADOW_CAP = 200000 };
    static int shadow[SHADOW_CAP];
    size_t shadow_n = 0;
    unsigned long long s = 0xC0FFEEull;
    for (int step = 0; step < 100000; step++) {
        unsigned long long r = xs_next(&s);
        // 50/50 push vs pop, always pushing when empty.
        if (shadow_n == 0 || (r & 1)) {
            int v = (int)(r & 0xFFFFF);
            darray_push(a, v);
            shadow[shadow_n++] = v;
        } else {
            int got = darray_pop(a);
            int exp = shadow[--shadow_n];
            ASSERT(got == exp);
        }
        ASSERT(darray_size(a) == shadow_n);
    }
    darray_destroy(a);
}

int main(void) {
    printf("test_darray:\n");
    RUN(test_empty_create_destroy);
    RUN(test_single_push_pop);
    RUN(test_push_1000_in_order);
    RUN(test_set_overwrites);
    RUN(test_resize_count_log_n);
    RUN(test_pop_all_and_shrink_to_fit);
    RUN(test_reserve_prevents_growth);
    RUN(test_growth_factor_1_5);
    RUN(test_shrink_on_pop_is_amortized);
    RUN(test_stress_random_push_pop);
    printf("  OK\n");
    return 0;
}
