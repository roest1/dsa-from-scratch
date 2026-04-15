#define _POSIX_C_SOURCE 200809L

#include "ht_open_addr.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    SLOT_EMPTY = 0,
    SLOT_OCCUPIED,
    SLOT_TOMBSTONE
} slot_state_t;

typedef struct {
    slot_state_t state;
    char        *key;
    int          value;
} ht_slot_t;

struct ht_oa_t {
    ht_slot_t *slots;
    size_t     capacity;
    size_t     size;
    size_t     tombstones;
    int        autogrow;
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

ht_oa_t *ht_oa_create(size_t initial_capacity) {
    ht_oa_t *ht = calloc(1, sizeof(*ht));
    if (!ht) return NULL;
    ht->capacity = next_power_of_two(initial_capacity < 8 ? 8 : initial_capacity);
    ht->slots    = calloc(ht->capacity, sizeof(ht_slot_t));
    ht->autogrow = 1;
    if (!ht->slots) {
        free(ht);
        return NULL;
    }
    return ht;
}

void ht_oa_set_autogrow(ht_oa_t *ht, int on) { ht->autogrow = on ? 1 : 0; }

void ht_oa_destroy(ht_oa_t *ht) {
    if (!ht) return;
    for (size_t i = 0; i < ht->capacity; i++) {
        if (ht->slots[i].state == SLOT_OCCUPIED) free(ht->slots[i].key);
    }
    free(ht->slots);
    free(ht);
}

static size_t ht_oa_probe(const ht_oa_t *ht, const char *key, int *found_out) {
    size_t mask       = ht->capacity - 1;
    size_t home       = fnv1a(key) & mask;
    size_t first_tomb = SIZE_MAX;
    for (size_t i = 0; i < ht->capacity; i++) {
        size_t           p = (home + i) & mask;
        const ht_slot_t *s = &ht->slots[p];
        if (s->state == SLOT_EMPTY) {
            *found_out = 0;
            return first_tomb != SIZE_MAX ? first_tomb : p;
        }
        if (s->state == SLOT_TOMBSTONE) {
            if (first_tomb == SIZE_MAX) first_tomb = p;
            continue;
        }
        if (strcmp(s->key, key) == 0) {
            *found_out = 1;
            return p;
        }
    }
    *found_out = 0;
    return first_tomb;
}

static int ht_oa_resize(ht_oa_t *ht, size_t new_capacity) {
    ht_slot_t *new_slots = calloc(new_capacity, sizeof(ht_slot_t));
    if (!new_slots) return -1;
    ht_slot_t *old_slots    = ht->slots;
    size_t     old_capacity = ht->capacity;
    ht->slots      = new_slots;
    ht->capacity   = new_capacity;
    ht->size       = 0;
    ht->tombstones = 0;
    for (size_t i = 0; i < old_capacity; i++) {
        if (old_slots[i].state != SLOT_OCCUPIED) continue;
        int        found;
        size_t     p = ht_oa_probe(ht, old_slots[i].key, &found);
        ht_slot_t *s = &ht->slots[p];
        s->state = SLOT_OCCUPIED;
        s->key   = old_slots[i].key;
        s->value = old_slots[i].value;
        ht->size++;
    }
    free(old_slots);
    return 0;
}

int ht_oa_put(ht_oa_t *ht, const char *key, int value) {
    // Count tombstones against the threshold so a delete-heavy workload
    // still triggers rebuilds that reclaim slots.
    if (ht->autogrow &&
        (double)(ht->size + ht->tombstones + 1) / (double)ht->capacity > 0.5) {
        if (ht_oa_resize(ht, ht->capacity * 2) != 0) return -1;
    }
    int    found;
    size_t p = ht_oa_probe(ht, key, &found);
    if (p == SIZE_MAX) return -1;
    ht_slot_t *s = &ht->slots[p];
    if (found) {
        s->value = value;
        return 0;
    }
    if (s->state == SLOT_TOMBSTONE) ht->tombstones--;
    s->state = SLOT_OCCUPIED;
    s->key   = strdup(key);
    s->value = value;
    ht->size++;
    return 1;
}

int ht_oa_get(const ht_oa_t *ht, const char *key, int *out) {
    int    found;
    size_t p = ht_oa_probe(ht, key, &found);
    if (!found) return 0;
    if (out) *out = ht->slots[p].value;
    return 1;
}

int ht_oa_del(ht_oa_t *ht, const char *key) {
    int    found;
    size_t p = ht_oa_probe(ht, key, &found);
    if (!found) return 0;
    free(ht->slots[p].key);
    ht->slots[p].key   = NULL;
    ht->slots[p].state = SLOT_TOMBSTONE;
    ht->size--;
    ht->tombstones++;
    return 1;
}

size_t ht_oa_size(const ht_oa_t *ht)     { return ht->size; }
size_t ht_oa_capacity(const ht_oa_t *ht) { return ht->capacity; }

double ht_oa_load_factor(const ht_oa_t *ht) {
    return (double)ht->size / (double)ht->capacity;
}

double ht_oa_avg_probe_len(const ht_oa_t *ht) {
    if (ht->size == 0) return 0.0;
    size_t mask  = ht->capacity - 1;
    size_t total = 0;
    for (size_t i = 0; i < ht->capacity; i++) {
        if (ht->slots[i].state != SLOT_OCCUPIED) continue;
        size_t home = fnv1a(ht->slots[i].key) & mask;
        size_t dist = (i + ht->capacity - home) & mask;
        total += dist + 1;
    }
    return (double)total / (double)ht->size;
}
