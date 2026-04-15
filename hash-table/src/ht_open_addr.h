#ifndef HT_OPEN_ADDR_H
#define HT_OPEN_ADDR_H

#include <stddef.h>

typedef struct ht_oa_t ht_oa_t;

ht_oa_t *ht_oa_create(size_t initial_capacity);
void     ht_oa_destroy(ht_oa_t *ht);

int      ht_oa_put(ht_oa_t *ht, const char *key, int value);
int      ht_oa_get(const ht_oa_t *ht, const char *key, int *out);
int      ht_oa_del(ht_oa_t *ht, const char *key);

// Disable auto-resize. For benchmarking at controlled load factors; do not
// use in production code, which should let the table grow itself.
void     ht_oa_set_autogrow(ht_oa_t *ht, int on);

size_t   ht_oa_size(const ht_oa_t *ht);
size_t   ht_oa_capacity(const ht_oa_t *ht);
double   ht_oa_load_factor(const ht_oa_t *ht);

double   ht_oa_avg_probe_len(const ht_oa_t *ht);

#endif
