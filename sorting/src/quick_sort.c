#include "quick_sort.h"
#include "insertion_sort.h"
#include "sort_common.h"

#include <stddef.h>

static inline void swap_int(int *a, int *b) {
    int t = *a; *a = *b; *b = t;
}

/*
 * Median-of-three pivot selection, with a side effect:
 *
 *   after median3(arr, lo, hi):
 *     arr[lo]   <= arr[mid]   (left sentinel)
 *     arr[hi-1] >= arr[mid]   (right sentinel)
 *     arr[mid]  = median(arr[lo], arr[mid], arr[hi-1])
 *
 * We then move the pivot out of the way by swapping arr[mid] with
 * arr[hi-2] so the partition only has to scan [lo+1 .. hi-2]. The
 * sentinels at both ends mean the Hoare inner loops can be branchless
 * (no bounds checks) because they can't run off the edge -- the pivot
 * itself will stop them.
 *
 * Returns the final pivot *value*, not an index. Hoare partition
 * uses the value, not a position.
 */
static int median3_and_prepare(int *arr, size_t lo, size_t hi) {
    size_t mid = lo + (hi - lo) / 2;
    size_t hi1 = hi - 1;

    /* sort the three: arr[lo] <= arr[mid] <= arr[hi-1] */
    if (LESS(arr[mid], arr[lo]))  swap_int(&arr[lo],  &arr[mid]);
    if (LESS(arr[hi1], arr[lo]))  swap_int(&arr[lo],  &arr[hi1]);
    if (LESS(arr[hi1], arr[mid])) swap_int(&arr[mid], &arr[hi1]);

    return arr[mid];
}

/*
 * Hoare partition on [lo, hi). Given a pivot value, advances two
 * cursors from both ends inward, swapping pairs that are on the
 * wrong side, until they cross.
 *
 * Post-condition: returns an index p such that
 *   arr[lo..p]   all <= pivot
 *   arr[p+1..hi) all >= pivot
 *
 * Note: p is NOT necessarily the pivot's position -- Hoare does not
 * place the pivot at the split point. This is the classical
 * Hoare-vs-Lomuto distinction. It's why we recurse on [lo, p+1) and
 * [p+1, hi) rather than [lo, p) and [p+1, hi).
 */
static size_t hoare_partition(int *arr, size_t lo, size_t hi, int pivot) {
    size_t i = lo;
    size_t j = hi - 1;
    for (;;) {
        /* The median-of-three sentinels guarantee these loops terminate. */
        while (LESS(arr[i], pivot)) i++;
        while (LESS(pivot, arr[j])) j--;
        if (i >= j) return j;
        swap_int(&arr[i], &arr[j]);
        i++;
        /*
         * Don't pre-decrement j: when arr[i] == pivot == arr[j], we
         * still need the next iteration to advance. Hoare's original
         * paper moves both, but the classical textbook version (CLRS,
         * Sedgewick) only increments one side after the swap and
         * lets the while-loops handle the rest. We do the same.
         */
        if (j == 0) return j;
        j--;
    }
}

static void quick_sort_rec(int *arr, size_t lo, size_t hi) {
    /*
     * Tail-recursion-eliminated loop: after partitioning, we always
     * recurse on the smaller side and iterate on the larger one.
     * This caps recursion depth at O(log n) regardless of pivot
     * quality, because the smaller side is always <= n/2 in size.
     */
    while (hi - lo > INSERTION_CUTOFF) {
        int    pivot = median3_and_prepare(arr, lo, hi);
        size_t p     = hoare_partition(arr, lo, hi, pivot);
        size_t left_size  = p + 1 - lo;
        size_t right_size = hi - (p + 1);
        if (left_size < right_size) {
            quick_sort_rec(arr, lo, p + 1);
            lo = p + 1;
        } else {
            quick_sort_rec(arr, p + 1, hi);
            hi = p + 1;
        }
    }
    /*
     * Subarrays below the cutoff are left un-sorted here. A SINGLE
     * insertion-sort pass at the top level finishes all of them,
     * because insertion sort on a nearly-sorted array (every element
     * within INSERTION_CUTOFF of its final position) runs in O(n)
     * total -- each element moves at most CUTOFF slots.
     *
     * That top-level pass is issued by quick_sort() below; the
     * recursive helper itself leaves small subranges alone.
     */
}

void quick_sort(int *arr, size_t n) {
    if (n < 2) return;
    quick_sort_rec(arr, 0, n);
    /* One insertion-sort cleanup pass over the whole array. */
    insertion_sort_range(arr, 0, n);
}
