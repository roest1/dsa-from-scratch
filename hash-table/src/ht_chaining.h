#ifndef HT_CHAINING_H
#define HT_CHAINING_H

#include <stddef.h>

typedef struct ht_chain_t ht_chain_t;

ht_chain_t *ht_chain_create(size_t initial_capacity);
void        ht_chain_destroy(ht_chain_t *ht);

int         ht_chain_put(ht_chain_t *ht, const char *key, int value);
int         ht_chain_get(const ht_chain_t *ht, const char *key, int *out);
int         ht_chain_del(ht_chain_t *ht, const char *key);

// Disable auto-resize. For benchmarking at controlled load factors; do not
// use in production code, which should let the table grow itself.
void        ht_chain_set_autogrow(ht_chain_t *ht, int on);

size_t      ht_chain_size(const ht_chain_t *ht);
size_t      ht_chain_capacity(const ht_chain_t *ht);
double      ht_chain_load_factor(const ht_chain_t *ht);

double      ht_chain_avg_chain_len(const ht_chain_t *ht);
size_t      ht_chain_max_chain_len(const ht_chain_t *ht);

#endif
