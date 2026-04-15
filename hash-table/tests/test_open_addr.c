#include "ht_open_addr.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_create_destroy(void) {
    ht_oa_t *ht = ht_oa_create(16);
    ASSERT(ht != NULL);
    ASSERT(ht_oa_size(ht) == 0);
    ASSERT(ht_oa_capacity(ht) >= 16);
    ht_oa_destroy(ht);
}

static void test_put_get(void) {
    ht_oa_t *ht = ht_oa_create(16);
    int      v;
    ASSERT(ht_oa_put(ht, "alpha", 1) == 1);
    ASSERT(ht_oa_put(ht, "beta", 2) == 1);
    ASSERT(ht_oa_put(ht, "gamma", 3) == 1);
    ASSERT(ht_oa_size(ht) == 3);
    ASSERT(ht_oa_get(ht, "alpha", &v) == 1 && v == 1);
    ASSERT(ht_oa_get(ht, "beta",  &v) == 1 && v == 2);
    ASSERT(ht_oa_get(ht, "gamma", &v) == 1 && v == 3);
    ASSERT(ht_oa_get(ht, "delta", &v) == 0);
    ht_oa_destroy(ht);
}

static void test_overwrite(void) {
    ht_oa_t *ht = ht_oa_create(16);
    int      v;
    ASSERT(ht_oa_put(ht, "k", 1) == 1);
    ASSERT(ht_oa_put(ht, "k", 2) == 0);
    ASSERT(ht_oa_put(ht, "k", 3) == 0);
    ASSERT(ht_oa_size(ht) == 1);
    ASSERT(ht_oa_get(ht, "k", &v) == 1 && v == 3);
    ht_oa_destroy(ht);
}

static void test_delete_and_tombstones(void) {
    ht_oa_t *ht = ht_oa_create(16);
    int      v;
    ht_oa_put(ht, "a", 1);
    ht_oa_put(ht, "b", 2);
    ht_oa_put(ht, "c", 3);
    ASSERT(ht_oa_del(ht, "b") == 1);
    ASSERT(ht_oa_size(ht) == 2);
    ASSERT(ht_oa_get(ht, "b", &v) == 0);
    ASSERT(ht_oa_get(ht, "a", &v) == 1 && v == 1);
    ASSERT(ht_oa_get(ht, "c", &v) == 1 && v == 3);
    // Reinserting the deleted key must reuse the slot, not grow the table.
    ASSERT(ht_oa_put(ht, "b", 42) == 1);
    ASSERT(ht_oa_get(ht, "b", &v) == 1 && v == 42);
    ASSERT(ht_oa_del(ht, "nope") == 0);
    ht_oa_destroy(ht);
}

static void test_resize_preserves_entries(void) {
    ht_oa_t *ht           = ht_oa_create(8);
    size_t   starting_cap = ht_oa_capacity(ht);
    char     key[32];
    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof(key), "key-%d", i);
        ASSERT(ht_oa_put(ht, key, i) == 1);
    }
    ASSERT(ht_oa_capacity(ht) > starting_cap);
    ASSERT(ht_oa_size(ht) == 1000);
    for (int i = 0; i < 1000; i++) {
        int v;
        snprintf(key, sizeof(key), "key-%d", i);
        ASSERT(ht_oa_get(ht, key, &v) == 1);
        ASSERT(v == i);
    }
    ASSERT(ht_oa_load_factor(ht) <= 0.5);
    ht_oa_destroy(ht);
}

static void test_churn(void) {
    // Insert, delete, reinsert many times. This stresses tombstone handling:
    // without rebuilds that reclaim tombstones, probe length grows unbounded.
    ht_oa_t *ht = ht_oa_create(16);
    char     key[32];
    for (int round = 0; round < 5; round++) {
        for (int i = 0; i < 500; i++) {
            snprintf(key, sizeof(key), "r%d-%d", round, i);
            ASSERT(ht_oa_put(ht, key, i) == 1);
        }
        for (int i = 0; i < 500; i++) {
            snprintf(key, sizeof(key), "r%d-%d", round, i);
            ASSERT(ht_oa_del(ht, key) == 1);
        }
    }
    ASSERT(ht_oa_size(ht) == 0);
    ht_oa_destroy(ht);
}

int main(void) {
    printf("test_open_addr:\n");
    RUN(test_create_destroy);
    RUN(test_put_get);
    RUN(test_overwrite);
    RUN(test_delete_and_tombstones);
    RUN(test_resize_preserves_entries);
    RUN(test_churn);
    printf("  OK\n");
    return 0;
}
