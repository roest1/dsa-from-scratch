#include "stack.h"
#include "darray.h"

#include <stdlib.h>

struct stack {
    darray *a;
};

stack *stack_create(void) {
    stack *s = malloc(sizeof(*s));
    if (!s) abort();
    s->a = darray_create();
    return s;
}

void stack_destroy(stack *s) {
    if (!s) return;
    darray_destroy(s->a);
    free(s);
}

void stack_push(stack *s, int value) { darray_push(s->a, value); }

int stack_pop(stack *s) { return darray_pop(s->a); }

int stack_peek(const stack *s) {
    return darray_get(s->a, darray_size(s->a) - 1);
}

size_t stack_size(const stack *s)  { return darray_size(s->a); }
bool   stack_empty(const stack *s) { return darray_empty(s->a); }
