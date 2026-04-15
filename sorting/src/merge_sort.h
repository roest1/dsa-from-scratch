#ifndef MERGE_SORT_H
#define MERGE_SORT_H

#include <stddef.h>

/*
 * Classical top-down recursive merge sort on int arrays.
 *
 * Recursion: split [lo, hi) at mid = (lo + hi) / 2, sort each half,
 * merge the two sorted halves into a pre-allocated auxiliary buffer,
 * then copy back.
 *
 * Stability: the merge step chooses the left element on ties (uses
 * `!(right < left)` rather than `right <= left`), so elements with
 * equal keys retain their original relative order.
 *
 * Complexity:
 *   T(n) = 2 T(n/2) + Theta(n)   -- master theorem case 2 -> Theta(n log n)
 *   time   Theta(n log n)        -- best, average, and worst
 *   space  Theta(n)              -- the auxiliary buffer
 *
 * Returns 0 on success, -1 on allocation failure (aux buffer too big).
 * For clarity in the chapter, the public `merge_sort` wraps this and
 * aborts on allocation failure; use `merge_sort_try` if you need to
 * handle the error yourself.
 */
void merge_sort(int *arr, size_t n);
int  merge_sort_try(int *arr, size_t n);

/*
 * Stable merge sort with a comparator, for the stability test. The
 * comparator returns true iff a should come strictly before b. The
 * element size in bytes lets this work on arbitrary structs.
 */
typedef int (*sort_less_fn)(const void *a, const void *b);
int  merge_sort_generic(void *base, size_t n, size_t elem_size,
                        sort_less_fn less);

#endif
