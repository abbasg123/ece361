#ifndef HT_H
#define HT_H

#include <stddef.h>

typedef struct ht ht_t;

/*
 * Creates an empty table with nbuckets buckets; no input restrictions.
 * Returns NULL for zero buckets or allocation failure.
 */
ht_t *ht_create(size_t nbuckets);

/* Frees a live table and all its nodes; accepts NULL. Returns nothing. */
void ht_destroy(ht_t *t);

/*
 * Adds one occurrence of a nonnegative key to a live table.
 * Returns 0 on success, or -1 for NULL/allocation failure without changing t.
 */
int ht_add(ht_t *t, int key);

/*
 * Returns the count of a nonnegative key in a live table.
 * Returns 0 if the key is absent or t is NULL.
 */
size_t ht_count(const ht_t *t, int key);

/* Returns the number of distinct keys in a live table, or 0 for NULL. */
size_t ht_size(const ht_t *t);

/* Returns the most nodes in any bucket of a live table; 0 if empty or NULL. */
size_t ht_longest_chain(const ht_t *t);

#endif
