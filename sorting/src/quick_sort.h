#ifndef QUICK_SORT_H
#define QUICK_SORT_H

#include <stddef.h>

/*
 * In-place quicksort on int arrays, engineered with three standard
 * techniques that together dodge the classical O(n^2) pitfalls:
 *
 *   1. Hoare partition -- two cursors converge from both ends. Handles
 *      duplicate pivots gracefully (unlike Lomuto, which degenerates
 *      to O(n^2) on all-equal input).
 *
 *   2. Median-of-three pivot -- pivot = median(arr[lo], arr[mid],
 *      arr[hi-1]). Already-sorted and reverse-sorted input become
 *      average-case, not worst-case.
 *
 *   3. Insertion-sort cutoff at n < INSERTION_CUTOFF -- small
 *      subarrays are finished by insertion sort, because its
 *      constants beat quicksort's for n below ~16. This is what
 *      std::sort (libstdc++) does in its introsort.
 *
 * What this implementation deliberately does NOT do: the heapsort
 * fallback that makes true introsort worst-case O(n log n). If an
 * adversary knew the exact pivot-selection rule, they could still
 * construct input that blows recursion. For realistic data the
 * median-of-three is enough.
 *
 * Complexity:
 *   expected   Theta(n log n)
 *   worst      Theta(n^2)   -- adversarial, vanishingly unlikely in practice
 *   space      O(log n)     -- recursion stack; we recurse on the smaller
 *                             side and iterate on the larger to bound it
 *   stability  NOT stable
 */
void quick_sort(int *arr, size_t n);

/* Tunable: subarrays smaller than this are finished with insertion sort. */
#ifndef INSERTION_CUTOFF
#define INSERTION_CUTOFF 16
#endif

#endif
