#ifndef SORT_COMMON_H
#define SORT_COMMON_H

#include <stddef.h>
#include <stdint.h>

/*
 * Comparison counter. Each sort bumps this global on every pairwise
 * element comparison. The benchmark clears it before a run and reads
 * it after to get an exact comparison count; the tests ignore it.
 *
 * This keeps the core implementations loop-clean: the increment lives
 * inside a single `LESS` macro, not sprinkled across the code.
 */
extern uint64_t sort_cmp_counter;

static inline void sort_cmp_reset(void) { sort_cmp_counter = 0; }
static inline uint64_t sort_cmp_count(void) { return sort_cmp_counter; }

/*
 * LESS(a, b) -> true iff a < b, counted. Used by all three sorts so
 * their comparison counts are measured consistently.
 */
#define LESS(a, b) (sort_cmp_counter++, (a) < (b))

#endif
