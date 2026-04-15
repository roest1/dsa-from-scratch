#define _POSIX_C_SOURCE 200809L

#include "ht_chaining.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct ht_node {
    char            *key;
    int              value;
    struct ht_node  *next;
} ht_node_t;

struct ht_chain_t {
    ht_node_t **buckets;
    size_t      capacity;
    size_t      size;
    int         autogrow;
};

static uint64_t fnv1a(const char *s) {
    uint64_t h = 0xcbf29ce484222325ULL;
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 0x100000001b3ULL;
    }
    return h;
}

static size_t next_power_of_two(size_t n) {
    size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

ht_chain_t *ht_chain_create(size_t initial_capacity) {
    ht_chain_t *ht = calloc(1, sizeof(*ht));
    if (!ht) return NULL;
    ht->capacity = next_power_of_two(initial_capacity < 8 ? 8 : initial_capacity);
    ht->buckets  = calloc(ht->capacity, sizeof(ht_node_t *));
    ht->autogrow = 1;
    if (!ht->buckets) {
        free(ht);
        return NULL;
    }
    return ht;
}

void ht_chain_set_autogrow(ht_chain_t *ht, int on) { ht->autogrow = on ? 1 : 0; }

void ht_chain_destroy(ht_chain_t *ht) {
    if (!ht) return;
    for (size_t i = 0; i < ht->capacity; i++) {
        ht_node_t *n = ht->buckets[i];
        while (n) {
            ht_node_t *next = n->next;
            free(n->key);
            free(n);
            n = next;
        }
    }
    free(ht->buckets);
    free(ht);
}

static int ht_chain_resize(ht_chain_t *ht, size_t new_capacity) {
    ht_node_t **new_buckets = calloc(new_capacity, sizeof(ht_node_t *));
    if (!new_buckets) return -1;
    for (size_t i = 0; i < ht->capacity; i++) {
        ht_node_t *n = ht->buckets[i];
        while (n) {
            ht_node_t *next = n->next;
            size_t     idx  = fnv1a(n->key) & (new_capacity - 1);
            n->next         = new_buckets[idx];
            new_buckets[idx] = n;
            n = next;
        }
    }
    free(ht->buckets);
    ht->buckets  = new_buckets;
    ht->capacity = new_capacity;
    return 0;
}

int ht_chain_put(ht_chain_t *ht, const char *key, int value) {
    if (ht->autogrow &&
        (double)(ht->size + 1) / (double)ht->capacity > 0.75) {
        if (ht_chain_resize(ht, ht->capacity * 2) != 0) return -1;
    }
    size_t idx = fnv1a(key) & (ht->capacity - 1);
    for (ht_node_t *n = ht->buckets[idx]; n; n = n->next) {
        if (strcmp(n->key, key) == 0) {
            n->value = value;
            return 0;
        }
    }
    ht_node_t *node = malloc(sizeof(*node));
    if (!node) return -1;
    node->key   = strdup(key);
    node->value = value;
    node->next  = ht->buckets[idx];
    ht->buckets[idx] = node;
    ht->size++;
    return 1;
}

int ht_chain_get(const ht_chain_t *ht, const char *key, int *out) {
    size_t idx = fnv1a(key) & (ht->capacity - 1);
    for (ht_node_t *n = ht->buckets[idx]; n; n = n->next) {
        if (strcmp(n->key, key) == 0) {
            if (out) *out = n->value;
            return 1;
        }
    }
    return 0;
}

int ht_chain_del(ht_chain_t *ht, const char *key) {
    size_t       idx  = fnv1a(key) & (ht->capacity - 1);
    ht_node_t  **prev = &ht->buckets[idx];
    for (ht_node_t *n = *prev; n; prev = &n->next, n = n->next) {
        if (strcmp(n->key, key) == 0) {
            *prev = n->next;
            free(n->key);
            free(n);
            ht->size--;
            return 1;
        }
    }
    return 0;
}

size_t ht_chain_size(const ht_chain_t *ht)     { return ht->size; }
size_t ht_chain_capacity(const ht_chain_t *ht) { return ht->capacity; }

double ht_chain_load_factor(const ht_chain_t *ht) {
    return (double)ht->size / (double)ht->capacity;
}

double ht_chain_avg_chain_len(const ht_chain_t *ht) {
    size_t occupied = 0, total = 0;
    for (size_t i = 0; i < ht->capacity; i++) {
        size_t len = 0;
        for (ht_node_t *n = ht->buckets[i]; n; n = n->next) len++;
        if (len > 0) { occupied++; total += len; }
    }
    return occupied ? (double)total / (double)occupied : 0.0;
}

size_t ht_chain_max_chain_len(const ht_chain_t *ht) {
    size_t max = 0;
    for (size_t i = 0; i < ht->capacity; i++) {
        size_t len = 0;
        for (ht_node_t *n = ht->buckets[i]; n; n = n->next) len++;
        if (len > max) max = len;
    }
    return max;
}
