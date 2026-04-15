#include "insertion_sort.h"
#include "sort_common.h"

void insertion_sort_range(int *arr, size_t lo, size_t hi) {
    /*
     * Standard insertion sort over [lo, hi). At each step, element at
     * index i is bubbled left until arr[j-1] <= arr[j]. We use LESS,
     * not >=, so that equal elements never cross -- this is what makes
     * insertion sort stable.
     */
    for (size_t i = lo + 1; i < hi; i++) {
        int    x = arr[i];
        size_t j = i;
        while (j > lo && LESS(x, arr[j - 1])) {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = x;
    }
}

void insertion_sort(int *arr, size_t n) {
    if (n < 2) return;
    insertion_sort_range(arr, 0, n);
}
