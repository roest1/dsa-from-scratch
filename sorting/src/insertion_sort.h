#ifndef INSERTION_SORT_H
#define INSERTION_SORT_H

#include <stddef.h>

/*
 * Classic in-place insertion sort on int arrays.
 *
 * Loop invariant at the start of iteration i: arr[0..i-1] is sorted.
 * The inner loop slides arr[i] leftward over any strictly-greater
 * prefix elements until it finds a slot where the predecessor is not
 * greater. Elements that compare equal do NOT swap, so the sort is
 * stable.
 *
 * Complexity:
 *   best   O(n)     -- already sorted: inner loop exits on first compare
 *   avg    O(n^2)   -- expected inversions in a random permutation = n(n-1)/4
 *   worst  O(n^2)   -- reversed input, exactly n(n-1)/2 inversions
 *   space  O(1)
 */
void insertion_sort(int *arr, size_t n);

/* Sort the half-open range [lo, hi). Used by quick_sort for small cutoffs. */
void insertion_sort_range(int *arr, size_t lo, size_t hi);

#endif
