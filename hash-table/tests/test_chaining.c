#include "ht_chaining.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_create_destroy(void) {
    ht_chain_t *ht = ht_chain_create(16);
    ASSERT(ht != NULL);
    ASSERT(ht_chain_size(ht) == 0);
    ASSERT(ht_chain_capacity(ht) >= 16);
    ht_chain_destroy(ht);
}

static void test_put_get(void) {
    ht_chain_t *ht = ht_chain_create(16);
    int         v;
    ASSERT(ht_chain_put(ht, "alpha", 1) == 1);
    ASSERT(ht_chain_put(ht, "beta", 2) == 1);
    ASSERT(ht_chain_put(ht, "gamma", 3) == 1);
    ASSERT(ht_chain_size(ht) == 3);
    ASSERT(ht_chain_get(ht, "alpha", &v) == 1 && v == 1);
    ASSERT(ht_chain_get(ht, "beta",  &v) == 1 && v == 2);
    ASSERT(ht_chain_get(ht, "gamma", &v) == 1 && v == 3);
    ASSERT(ht_chain_get(ht, "delta", &v) == 0);
    ht_chain_destroy(ht);
}

static void test_overwrite(void) {
    ht_chain_t *ht = ht_chain_create(16);
    int         v;
    ASSERT(ht_chain_put(ht, "k", 1) == 1);
    ASSERT(ht_chain_put(ht, "k", 2) == 0);
    ASSERT(ht_chain_put(ht, "k", 3) == 0);
    ASSERT(ht_chain_size(ht) == 1);
    ASSERT(ht_chain_get(ht, "k", &v) == 1 && v == 3);
    ht_chain_destroy(ht);
}

static void test_delete(void) {
    ht_chain_t *ht = ht_chain_create(16);
    int         v;
    ht_chain_put(ht, "a", 1);
    ht_chain_put(ht, "b", 2);
    ht_chain_put(ht, "c", 3);
    ASSERT(ht_chain_del(ht, "b") == 1);
    ASSERT(ht_chain_size(ht) == 2);
    ASSERT(ht_chain_get(ht, "b", &v) == 0);
    ASSERT(ht_chain_get(ht, "a", &v) == 1 && v == 1);
    ASSERT(ht_chain_get(ht, "c", &v) == 1 && v == 3);
    ASSERT(ht_chain_del(ht, "b") == 0);
    ASSERT(ht_chain_del(ht, "nope") == 0);
    ht_chain_destroy(ht);
}

static void test_resize_preserves_entries(void) {
    ht_chain_t *ht = ht_chain_create(8);
    size_t      starting_cap = ht_chain_capacity(ht);
    char        key[32];
    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof(key), "key-%d", i);
        ASSERT(ht_chain_put(ht, key, i) == 1);
    }
    ASSERT(ht_chain_capacity(ht) > starting_cap);
    ASSERT(ht_chain_size(ht) == 1000);
    for (int i = 0; i < 1000; i++) {
        int v;
        snprintf(key, sizeof(key), "key-%d", i);
        ASSERT(ht_chain_get(ht, key, &v) == 1);
        ASSERT(v == i);
    }
    ASSERT(ht_chain_load_factor(ht) <= 0.75);
    ht_chain_destroy(ht);
}

static void test_chain_length_bounded(void) {
    ht_chain_t *ht = ht_chain_create(16);
    char        key[32];
    for (int i = 0; i < 10000; i++) {
        snprintf(key, sizeof(key), "item-%d", i);
        ht_chain_put(ht, key, i);
    }
    // Under load factor <= 0.75 and a reasonable hash, no chain should
    // balloon. This is a weak but meaningful sanity check on hash quality.
    size_t max = ht_chain_max_chain_len(ht);
    ASSERT(max < 20);
    ht_chain_destroy(ht);
}

int main(void) {
    printf("test_chaining:\n");
    RUN(test_create_destroy);
    RUN(test_put_get);
    RUN(test_overwrite);
    RUN(test_delete);
    RUN(test_resize_preserves_entries);
    RUN(test_chain_length_bounded);
    printf("  OK\n");
    return 0;
}
