#ifndef DA_STACK_H
#define DA_STACK_H

#include <stdbool.h>
#include <stddef.h>

// A LIFO stack implemented as a trivial wrapper over darray. Every operation
// inherits its complexity directly from the underlying dynamic array:
//
//   stack_push -> darray_push   amortized O(1)
//   stack_pop  -> darray_pop    O(1)
//   stack_peek -> darray_get    O(1)
//
// See README section "Stack — inherits everything". The whole file exists so
// the chapter can point at it and say: there is nothing here. The interesting
// part was proven in the darray section.

typedef struct stack stack;

stack *stack_create(void);
void   stack_destroy(stack *s);

void   stack_push(stack *s, int value);
int    stack_pop(stack *s);
int    stack_peek(const stack *s);

size_t stack_size(const stack *s);
bool   stack_empty(const stack *s);

#endif
