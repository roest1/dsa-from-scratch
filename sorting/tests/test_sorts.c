#define _POSIX_C_SOURCE 200809L

#include "insertion_sort.h"
#include "merge_sort.h"
#include "quick_sort.h"
#include "sort_common.h"
#include "test_common.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* -------- tiny PRNG: splitmix64, no libc rand ------------------------- */

static uint64_t sm_state = 0x9E3779B97F4A7C15ULL;
static void sm_seed(uint64_t s) { sm_state = s; }
static uint64_t sm_next(void) {
    uint64_t z = (sm_state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/* -------- invariant helpers ------------------------------------------ */

static int is_sorted(const int *a, size_t n) {
    for (size_t i = 1; i < n; i++) if (a[i - 1] > a[i]) return 0;
    return 1;
}

/*
 * Permutation check: sort a COPY of the original with stdlib qsort,
 * sort the candidate, verify the two sorted sequences are identical.
 * This catches a sort that produces a sorted-but-wrong output --
 * e.g. one that silently drops or duplicates an element.
 */
static int int_cmp_qsort(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static int is_permutation_of(const int *sorted_out, const int *orig,
                             size_t n) {
    int *copy = (int *)malloc(n * sizeof(int));
    memcpy(copy, orig, n * sizeof(int));
    qsort(copy, n, sizeof(int), int_cmp_qsort);
    int ok = (memcmp(copy, sorted_out, n * sizeof(int)) == 0);
    free(copy);
    return ok;
}

/* -------- a sort-function-pointer test runner ------------------------ */

typedef void (*sort_fn)(int *, size_t);

static void check_sort(sort_fn f, int *in, size_t n) {
    int *orig = (int *)malloc(n ? n * sizeof(int) : 1);
    if (n) memcpy(orig, in, n * sizeof(int));
    f(in, n);
    ASSERT(is_sorted(in, n));
    ASSERT(is_permutation_of(in, orig, n));
    free(orig);
}

/* -------- per-sort basic cases --------------------------------------- */

static void test_empty_and_singleton(sort_fn f) {
    int a[1] = {42};
    f(NULL, 0);     /* must not crash */
    f(a, 1);        /* one element */
    ASSERT(a[0] == 42);
}

static void test_two_elements(sort_fn f) {
    int a[2] = {1, 2};
    int b[2] = {2, 1};
    f(a, 2); ASSERT(a[0] == 1 && a[1] == 2);
    f(b, 2); ASSERT(b[0] == 1 && b[1] == 2);
}

static void test_already_sorted(sort_fn f) {
    int a[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    check_sort(f, a, sizeof(a) / sizeof(a[0]));
}

static void test_reverse_sorted(sort_fn f) {
    int a[] = {10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
    check_sort(f, a, sizeof(a) / sizeof(a[0]));
}

static void test_all_equal(sort_fn f) {
    int a[32];
    for (int i = 0; i < 32; i++) a[i] = 7;
    check_sort(f, a, 32);
}

static void test_random_sizes(sort_fn f) {
    size_t sizes[] = {3, 7, 16, 17, 31, 32, 33, 100, 1000};
    for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
        size_t n = sizes[s];
        int   *a = (int *)malloc(n * sizeof(int));
        sm_seed(0xC0FFEE ^ (uint64_t)n);
        for (size_t i = 0; i < n; i++) a[i] = (int)(sm_next() & 0xFFFF);
        check_sort(f, a, n);
        free(a);
    }
}

static void test_stress(sort_fn f) {
    size_t n = 10000;
    for (uint64_t seed = 1; seed <= 5; seed++) {
        int *a = (int *)malloc(n * sizeof(int));
        sm_seed(seed);
        for (size_t i = 0; i < n; i++) a[i] = (int)sm_next();
        check_sort(f, a, n);
        free(a);
    }
}

/* -------- named wrappers so the RUN macro shows clear names ---------- */

static void iv_empty(void)     { test_empty_and_singleton(insertion_sort); }
static void iv_two(void)       { test_two_elements(insertion_sort); }
static void iv_sorted(void)    { test_already_sorted(insertion_sort); }
static void iv_reversed(void)  { test_reverse_sorted(insertion_sort); }
static void iv_equal(void)     { test_all_equal(insertion_sort); }
static void iv_random(void)    { test_random_sizes(insertion_sort); }
static void iv_stress_small(void) {
    /* Insertion sort is O(n^2); keep the stress small. */
    size_t n = 2000;
    for (uint64_t seed = 1; seed <= 3; seed++) {
        int *a = (int *)malloc(n * sizeof(int));
        sm_seed(seed);
        for (size_t i = 0; i < n; i++) a[i] = (int)sm_next();
        check_sort(insertion_sort, a, n);
        free(a);
    }
}

static void mv_empty(void)     { test_empty_and_singleton(merge_sort); }
static void mv_two(void)       { test_two_elements(merge_sort); }
static void mv_sorted(void)    { test_already_sorted(merge_sort); }
static void mv_reversed(void)  { test_reverse_sorted(merge_sort); }
static void mv_equal(void)     { test_all_equal(merge_sort); }
static void mv_random(void)    { test_random_sizes(merge_sort); }
static void mv_stress(void)    { test_stress(merge_sort); }

static void qv_empty(void)     { test_empty_and_singleton(quick_sort); }
static void qv_two(void)       { test_two_elements(quick_sort); }
static void qv_sorted(void)    { test_already_sorted(quick_sort); }
static void qv_reversed(void)  { test_reverse_sorted(quick_sort); }
static void qv_equal(void)     { test_all_equal(quick_sort); }
static void qv_random(void)    { test_random_sizes(quick_sort); }
static void qv_stress(void)    { test_stress(quick_sort); }

/* -------- merge sort stability test ---------------------------------- */

/*
 * Stability test: generate (key, tag) pairs where many keys collide,
 * give each entry a tag equal to its *original* index, sort by key,
 * then walk the output and check that among entries with the same
 * key, the tags are in ascending order (== original order).
 *
 * We use merge_sort_generic (which takes a comparator) so we can
 * sort the struct array directly.
 */
typedef struct {
    int key;
    int tag;
} kv_t;

static int kv_less(const void *a, const void *b) {
    return ((const kv_t *)a)->key < ((const kv_t *)b)->key;
}

static void mv_stability(void) {
    size_t n = 5000;
    kv_t  *arr = (kv_t *)malloc(n * sizeof(kv_t));
    sm_seed(0xABCDEF);
    for (size_t i = 0; i < n; i++) {
        arr[i].key = (int)(sm_next() % 50); /* heavy collisions */
        arr[i].tag = (int)i;
    }
    ASSERT(merge_sort_generic(arr, n, sizeof(kv_t), kv_less) == 0);
    for (size_t i = 1; i < n; i++) {
        ASSERT(arr[i - 1].key <= arr[i].key);
        if (arr[i - 1].key == arr[i].key) {
            ASSERT(arr[i - 1].tag < arr[i].tag);
        }
    }
    free(arr);
}

/* -------- quicksort adversarial timing test -------------------------- */

/*
 * On sorted, reverse-sorted, and all-equal input, a naive quicksort
 * is O(n^2) and will time out on n = 200k. Ours -- with median-of-
 * three and Hoare partition -- must finish in a fraction of a
 * second. We use a generous 1-second wall-clock budget as a sanity
 * check, not a precise bound.
 */
static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void qv_adversarial(void) {
    size_t n = 200000;
    int   *a = (int *)malloc(n * sizeof(int));

    /* sorted */
    for (size_t i = 0; i < n; i++) a[i] = (int)i;
    double t0 = now_sec();
    quick_sort(a, n);
    double t1 = now_sec();
    ASSERT(is_sorted(a, n));
    ASSERT(t1 - t0 < 1.0);

    /* reverse sorted */
    for (size_t i = 0; i < n; i++) a[i] = (int)(n - i);
    t0 = now_sec();
    quick_sort(a, n);
    t1 = now_sec();
    ASSERT(is_sorted(a, n));
    ASSERT(t1 - t0 < 1.0);

    /* all equal -- the Hoare-vs-Lomuto case */
    for (size_t i = 0; i < n; i++) a[i] = 42;
    t0 = now_sec();
    quick_sort(a, n);
    t1 = now_sec();
    ASSERT(is_sorted(a, n));
    ASSERT(t1 - t0 < 1.0);

    free(a);
}

/* -------- main ------------------------------------------------------- */

int main(void) {
    printf("test_sorts:\n");

    printf(" insertion_sort:\n");
    RUN(iv_empty);
    RUN(iv_two);
    RUN(iv_sorted);
    RUN(iv_reversed);
    RUN(iv_equal);
    RUN(iv_random);
    RUN(iv_stress_small);

    printf(" merge_sort:\n");
    RUN(mv_empty);
    RUN(mv_two);
    RUN(mv_sorted);
    RUN(mv_reversed);
    RUN(mv_equal);
    RUN(mv_random);
    RUN(mv_stress);
    RUN(mv_stability);

    printf(" quick_sort:\n");
    RUN(qv_empty);
    RUN(qv_two);
    RUN(qv_sorted);
    RUN(qv_reversed);
    RUN(qv_equal);
    RUN(qv_random);
    RUN(qv_stress);
    RUN(qv_adversarial);

    printf("  OK\n");
    return 0;
}
