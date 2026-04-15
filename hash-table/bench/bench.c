#define _POSIX_C_SOURCE 200809L

// Hash table benchmark: measures the cost of put, successful get, and missing
// get as a function of the target load factor, for both chaining and open
// addressing variants. Uses fixed-seed pseudo-random string keys so runs are
// reproducible across machines.
//
// Strategy: the table capacity is held fixed and auto-resize is disabled.
// The number of inserts is chosen so that size/capacity lands exactly on the
// target load factor. This lets us measure each variant at the same load,
// without resize noise, and produces the curves in the chapter README.

#include "ht_chaining.h"
#include "ht_open_addr.h"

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

static uint64_t xs_state = 0x9e3779b97f4a7c15ULL;
static void     xs_seed(uint64_t s) { xs_state = s ? s : 0x9e3779b97f4a7c15ULL; }
static uint64_t xs_next(void) {
    uint64_t x = xs_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return xs_state = x;
}

static char **generate_keys(size_t n, uint64_t seed) {
    xs_seed(seed);
    char **keys = malloc(n * sizeof(char *));
    for (size_t i = 0; i < n; i++) {
        char   buf[32];
        size_t len = 8 + (xs_next() % 17);
        for (size_t j = 0; j < len; j++) {
            buf[j] = (char)('a' + (xs_next() % 26));
        }
        buf[len] = '\0';
        keys[i]  = strdup(buf);
    }
    return keys;
}

static void free_keys(char **keys, size_t n) {
    for (size_t i = 0; i < n; i++) free(keys[i]);
    free(keys);
}

typedef struct {
    size_t n;
    double put_ns;
    double hit_ns;
    double miss_ns;
    double achieved_load;
    double extra;
} bench_row_t;

static bench_row_t bench_chain(size_t capacity, double target_load,
                               char **keys, char **missing) {
    bench_row_t r = {0};
    size_t      n = (size_t)(target_load * (double)capacity);
    r.n           = n;
    ht_chain_t *ht = ht_chain_create(capacity);
    ht_chain_set_autogrow(ht, 0);

    double t0 = now_sec();
    for (size_t i = 0; i < n; i++) ht_chain_put(ht, keys[i], (int)i);
    double t1 = now_sec();

    volatile int sink = 0;
    for (size_t i = 0; i < n; i++) {
        int v;
        if (ht_chain_get(ht, keys[i], &v)) sink += v;
    }
    double t2 = now_sec();

    for (size_t i = 0; i < n; i++) {
        int v;
        if (ht_chain_get(ht, missing[i], &v)) sink += v;
    }
    double t3 = now_sec();
    (void)sink;

    r.put_ns        = (t1 - t0) * 1e9 / (double)n;
    r.hit_ns        = (t2 - t1) * 1e9 / (double)n;
    r.miss_ns       = (t3 - t2) * 1e9 / (double)n;
    r.achieved_load = ht_chain_load_factor(ht);
    r.extra         = ht_chain_avg_chain_len(ht);

    ht_chain_destroy(ht);
    return r;
}

static bench_row_t bench_oa(size_t capacity, double target_load,
                            char **keys, char **missing) {
    bench_row_t r  = {0};
    size_t      n  = (size_t)(target_load * (double)capacity);
    r.n            = n;
    ht_oa_t    *ht = ht_oa_create(capacity);
    ht_oa_set_autogrow(ht, 0);

    double t0 = now_sec();
    for (size_t i = 0; i < n; i++) ht_oa_put(ht, keys[i], (int)i);
    double t1 = now_sec();

    volatile int sink = 0;
    for (size_t i = 0; i < n; i++) {
        int v;
        if (ht_oa_get(ht, keys[i], &v)) sink += v;
    }
    double t2 = now_sec();

    for (size_t i = 0; i < n; i++) {
        int v;
        if (ht_oa_get(ht, missing[i], &v)) sink += v;
    }
    double t3 = now_sec();
    (void)sink;

    r.put_ns        = (t1 - t0) * 1e9 / (double)n;
    r.hit_ns        = (t2 - t1) * 1e9 / (double)n;
    r.miss_ns       = (t3 - t2) * 1e9 / (double)n;
    r.achieved_load = ht_oa_load_factor(ht);
    r.extra         = ht_oa_avg_probe_len(ht);

    ht_oa_destroy(ht);
    return r;
}

int main(int argc, char **argv) {
    size_t capacity = 1u << 20;  // 1,048,576 slots
    if (argc > 1) capacity = (size_t)strtoull(argv[1], NULL, 10);

    double loads[]   = {0.25, 0.50, 0.75, 0.90, 0.95};
    size_t nloads    = sizeof(loads) / sizeof(loads[0]);
    size_t max_items = (size_t)(loads[nloads - 1] * (double)capacity);

    printf("hash-table benchmark: capacity=%zu slots, string keys length 8..24\n",
           capacity);
    printf("auto-resize disabled; capacity fixed, N varied to hit target load\n");
    printf("all times are nanoseconds per operation, averaged over N ops\n\n");

    char **keys    = generate_keys(max_items, 0xC0FFEE);
    char **missing = generate_keys(max_items, 0xBADCAFE);

    printf("=== chaining ===\n");
    printf("%-8s  %-10s  %9s  %9s  %9s  %10s\n",
           "load", "N", "put(ns)", "hit(ns)", "miss(ns)", "avg_chain");
    for (size_t i = 0; i < nloads; i++) {
        bench_row_t r = bench_chain(capacity, loads[i], keys, missing);
        printf("%-8.2f  %-10zu  %9.1f  %9.1f  %9.1f  %10.3f\n",
               r.achieved_load, r.n, r.put_ns, r.hit_ns, r.miss_ns, r.extra);
    }

    printf("\n=== open addressing (linear probing) ===\n");
    printf("%-8s  %-10s  %9s  %9s  %9s  %10s\n",
           "load", "N", "put(ns)", "hit(ns)", "miss(ns)", "avg_probe");
    for (size_t i = 0; i < nloads; i++) {
        bench_row_t r = bench_oa(capacity, loads[i], keys, missing);
        printf("%-8.2f  %-10zu  %9.1f  %9.1f  %9.1f  %10.3f\n",
               r.achieved_load, r.n, r.put_ns, r.hit_ns, r.miss_ns, r.extra);
    }

    free_keys(keys, max_items);
    free_keys(missing, max_items);
    return 0;
}
