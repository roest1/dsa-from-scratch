#define _POSIX_C_SOURCE 200809L

/*
 * Sorting benchmark: times each sort on a matrix of input shapes and
 * sizes, and counts comparisons so we can compare the measured
 * comparison count per element against the theoretical curves:
 *
 *   merge sort:     ~n log2(n)      (bound: ceil log2(n!) )
 *   quick sort:     ~1.39 n log2(n) (average case, Sedgewick)
 *   insertion sort: ~n^2 / 4        (average), n^2/2 worst
 *
 * Shapes:
 *   random      -- the typical case
 *   sorted      -- best for insertion, adversarial for naive quicksort
 *   reversed    -- adversarial for naive quicksort
 *   equal       -- Lomuto-killer; Hoare handles it fine
 *   few_unique  -- 8 distinct values
 *
 * Output is per shape: a small ASCII table with N, ns/elem,
 * cmp/elem, and ns/(n log n) -- the last column is the "per-compare
 * nanosecond cost" and should be roughly constant across N for an
 * O(n log n) sort.
 */

#include "insertion_sort.h"
#include "merge_sort.h"
#include "quick_sort.h"
#include "sort_common.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* ---- splitmix64 PRNG (same as the test) ------------------------------ */
static uint64_t sm_state = 0x9E3779B97F4A7C15ULL;
static void sm_seed(uint64_t s) { sm_state = s; }
static uint64_t sm_next(void) {
    uint64_t z = (sm_state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/* ---- input generators ------------------------------------------------ */

typedef enum { IN_RANDOM, IN_SORTED, IN_REVERSED, IN_EQUAL, IN_FEW } input_t;

static const char *shape_name(input_t s) {
    switch (s) {
        case IN_RANDOM:   return "random";
        case IN_SORTED:   return "sorted";
        case IN_REVERSED: return "reversed";
        case IN_EQUAL:    return "all-equal";
        case IN_FEW:      return "few-unique";
    }
    return "?";
}

static void fill(int *a, size_t n, input_t shape, uint64_t seed) {
    sm_seed(seed);
    switch (shape) {
        case IN_RANDOM:
            for (size_t i = 0; i < n; i++) a[i] = (int)(sm_next() & 0x7FFFFFFF);
            break;
        case IN_SORTED:
            for (size_t i = 0; i < n; i++) a[i] = (int)i;
            break;
        case IN_REVERSED:
            for (size_t i = 0; i < n; i++) a[i] = (int)(n - i);
            break;
        case IN_EQUAL:
            for (size_t i = 0; i < n; i++) a[i] = 42;
            break;
        case IN_FEW:
            for (size_t i = 0; i < n; i++) a[i] = (int)(sm_next() & 7);
            break;
    }
}

/* ---- stdlib qsort baseline ------------------------------------------ */

static int int_cmp(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}
static void stdlib_qsort(int *arr, size_t n) {
    qsort(arr, n, sizeof(int), int_cmp);
}

/* ---- timing harness ------------------------------------------------- */

typedef void (*sort_fn)(int *, size_t);

typedef struct {
    const char *name;
    sort_fn     fn;
    int         counts_cmps; /* whether LESS() in our sorts tracks this */
    int         skip_large;  /* insertion sort: skip n > 20000 */
} sort_desc_t;

typedef struct {
    double ns_per_elem;
    double cmps_per_elem;
    double ns_per_nlogn;
} bench_row_t;

static bench_row_t bench_one(sort_fn fn, int *scratch, const int *master,
                             size_t n, int counts) {
    bench_row_t r = {0, 0, 0};
    memcpy(scratch, master, n * sizeof(int));
    sort_cmp_reset();
    double t0 = now_sec();
    fn(scratch, n);
    double t1 = now_sec();
    uint64_t cmps = sort_cmp_count();

    double dt_ns = (t1 - t0) * 1e9;
    r.ns_per_elem  = dt_ns / (double)n;
    if (counts) r.cmps_per_elem = (double)cmps / (double)n;

    double denom = (double)n * (log((double)n) / log(2.0));
    if (denom > 0) r.ns_per_nlogn = dt_ns / denom;
    return r;
}

static void run_shape(input_t shape, const size_t *sizes, size_t nsizes,
                      uint64_t seed) {
    const sort_desc_t sorts[] = {
        {"insertion", insertion_sort, 1, 1},
        {"merge",     merge_sort,     1, 0},
        {"quick",     quick_sort,     1, 0},
        {"qsort",     stdlib_qsort,   0, 0},
    };
    const size_t nsorts = sizeof(sorts) / sizeof(sorts[0]);

    printf("\n=== shape: %s ===\n", shape_name(shape));
    printf("%-12s %-10s %10s %10s %12s\n",
           "sort", "N", "ns/elem", "cmp/elem", "ns/(n log2 n)");

    for (size_t si = 0; si < nsorts; si++) {
        for (size_t zi = 0; zi < nsizes; zi++) {
            size_t n = sizes[zi];
            if (sorts[si].skip_large && n > 20000) continue;

            int *master  = (int *)malloc(n * sizeof(int));
            int *scratch = (int *)malloc(n * sizeof(int));
            fill(master, n, shape, seed);

            bench_row_t r = bench_one(sorts[si].fn, scratch, master, n,
                                      sorts[si].counts_cmps);

            if (sorts[si].counts_cmps) {
                printf("%-12s %-10zu %10.2f %10.2f %12.3f\n",
                       sorts[si].name, n, r.ns_per_elem,
                       r.cmps_per_elem, r.ns_per_nlogn);
            } else {
                printf("%-12s %-10zu %10.2f %10s %12.3f\n",
                       sorts[si].name, n, r.ns_per_elem,
                       "n/a", r.ns_per_nlogn);
            }

            free(master);
            free(scratch);
        }
    }
}

int main(void) {
    size_t sizes[]   = {1000, 10000, 100000, 1000000};
    size_t nsizes    = sizeof(sizes) / sizeof(sizes[0]);
    uint64_t seed    = 0xC0FFEE;

    printf("sorting benchmark: splitmix64 seed=0x%llx\n",
           (unsigned long long)seed);
    printf("comparison counts include ALL calls to LESS() in the inner\n");
    printf("loops (partition, merge, insertion); qsort can't be counted.\n");

    run_shape(IN_RANDOM,   sizes, nsizes, seed);
    run_shape(IN_SORTED,   sizes, nsizes, seed);
    run_shape(IN_REVERSED, sizes, nsizes, seed);
    run_shape(IN_EQUAL,    sizes, nsizes, seed);
    run_shape(IN_FEW,      sizes, nsizes, seed);

    /*
     * Theory comparison table: at n = 10^6,
     *   log2(n)        = 19.93
     *   n log2(n)      = 1.993 * 10^7 comparisons worth of shape
     *   1.39 log2(n)   = 27.70  (expected quicksort)
     * Pull those out of the measurements above for the README.
     */
    printf("\nreference: at n=1e6, log2(n)=%.2f, 1.39*log2(n)=%.2f\n",
           log(1e6) / log(2.0), 1.39 * log(1e6) / log(2.0));
    return 0;
}
