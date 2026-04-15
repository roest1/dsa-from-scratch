#include "stack.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>

static void test_create_destroy(void) {
    stack *s = stack_create();
    ASSERT(s != NULL);
    ASSERT(stack_empty(s));
    ASSERT(stack_size(s) == 0);
    stack_destroy(s);
}

static void test_lifo_order(void) {
    stack *s = stack_create();
    stack_push(s, 1);
    stack_push(s, 2);
    stack_push(s, 3);
    ASSERT(stack_peek(s) == 3);
    ASSERT(stack_pop(s) == 3);
    ASSERT(stack_pop(s) == 2);
    ASSERT(stack_pop(s) == 1);
    ASSERT(stack_empty(s));
    stack_destroy(s);
}

static void test_stress_vs_shadow(void) {
    stack *s = stack_create();
    enum { SHADOW_CAP = 200000 };
    static int shadow[SHADOW_CAP];
    size_t n = 0;
    unsigned long long rng = 0xBEEFull;
    for (int step = 0; step < 100000; step++) {
        unsigned long long r = xs_next(&rng);
        if (n == 0 || (r & 1)) {
            int v = (int)(r & 0xFFFFF);
            stack_push(s, v);
            shadow[n++] = v;
        } else {
            ASSERT(stack_peek(s) == shadow[n - 1]);
            int v = stack_pop(s);
            n--;
            ASSERT(v == shadow[n]);
        }
        ASSERT(stack_size(s) == n);
    }
    stack_destroy(s);
}

int main(void) {
    printf("test_stack:\n");
    RUN(test_create_destroy);
    RUN(test_lifo_order);
    RUN(test_stress_vs_shadow);
    printf("  OK\n");
    return 0;
}
