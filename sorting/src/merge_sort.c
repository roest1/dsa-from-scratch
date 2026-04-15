#include "merge_sort.h"
#include "sort_common.h"

#include <stdlib.h>
#include <string.h>

/*
 * Merge two adjacent sorted runs arr[lo..mid) and arr[mid..hi) into
 * aux[lo..hi), then copy back. `aux` is the caller-owned scratch
 * buffer -- we allocate it once at the top level rather than per
 * recursive call.
 *
 * Stability: on equal keys, the LEFT element is taken first. This is
 * why the right-vs-left test is `LESS(right, left)` (strictly less)
 * and not `<=`: if the keys are equal, the condition is false and the
 * left side wins, preserving the original relative order.
 */
static void merge(int *arr, int *aux, size_t lo, size_t mid, size_t hi) {
    size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (LESS(arr[j], arr[i])) {
            aux[k++] = arr[j++];
        } else {
            aux[k++] = arr[i++];
        }
    }
    while (i < mid) aux[k++] = arr[i++];
    while (j < hi)  aux[k++] = arr[j++];
    memcpy(arr + lo, aux + lo, (hi - lo) * sizeof(int));
}

static void merge_sort_rec(int *arr, int *aux, size_t lo, size_t hi) {
    if (hi - lo < 2) return;
    size_t mid = lo + (hi - lo) / 2;
    merge_sort_rec(arr, aux, lo, mid);
    merge_sort_rec(arr, aux, mid, hi);
    /*
     * Common optimization: if the last element of the left run is
     * already <= the first of the right, the runs are in order and
     * the merge is a no-op. This makes nearly-sorted input cheap and
     * helps explain the flattening of merge sort wall time on the
     * "sorted" input shape in the benchmark.
     */
    if (!LESS(arr[mid], arr[mid - 1])) return;
    merge(arr, aux, lo, mid, hi);
}

int merge_sort_try(int *arr, size_t n) {
    if (n < 2) return 0;
    int *aux = (int *)malloc(n * sizeof(int));
    if (!aux) return -1;
    merge_sort_rec(arr, aux, 0, n);
    free(aux);
    return 0;
}

void merge_sort(int *arr, size_t n) {
    if (merge_sort_try(arr, n) != 0) abort();
}

/*
 * Generic stable merge sort used only by the stability test. Kept
 * deliberately minimal -- it allocates a byte-buffer of n*elem_size
 * and does byte-level memcpy. The int version above is still the
 * one measured by the benchmark.
 */
static void merge_generic(unsigned char *arr, unsigned char *aux,
                          size_t lo, size_t mid, size_t hi,
                          size_t es, sort_less_fn less) {
    size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (less(arr + j * es, arr + i * es)) {
            memcpy(aux + k * es, arr + j * es, es); k++; j++;
        } else {
            memcpy(aux + k * es, arr + i * es, es); k++; i++;
        }
    }
    while (i < mid) { memcpy(aux + k * es, arr + i * es, es); k++; i++; }
    while (j < hi)  { memcpy(aux + k * es, arr + j * es, es); k++; j++; }
    memcpy(arr + lo * es, aux + lo * es, (hi - lo) * es);
}

static void merge_sort_generic_rec(unsigned char *arr, unsigned char *aux,
                                   size_t lo, size_t hi,
                                   size_t es, sort_less_fn less) {
    if (hi - lo < 2) return;
    size_t mid = lo + (hi - lo) / 2;
    merge_sort_generic_rec(arr, aux, lo, mid, es, less);
    merge_sort_generic_rec(arr, aux, mid, hi, es, less);
    merge_generic(arr, aux, lo, mid, hi, es, less);
}

int merge_sort_generic(void *base, size_t n, size_t elem_size,
                       sort_less_fn less) {
    if (n < 2) return 0;
    unsigned char *aux = (unsigned char *)malloc(n * elem_size);
    if (!aux) return -1;
    merge_sort_generic_rec((unsigned char *)base, aux, 0, n, elem_size, less);
    free(aux);
    return 0;
}
