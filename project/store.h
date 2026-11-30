#ifndef STORE_H
#define STORE_H

#include "fsm.h"
#include "sensor.h"
#include <stddef.h>
#include <stdint.h>

typedef struct
{
    reading_t reading;
    state_t state;
    uint32_t status;
} record_t;

typedef struct store store_t;
typedef void (*store_visit_fn)(const record_t *record, void *context);

/* Compare floor(temperature * 2); a and b must be non-NULL and finite. */
int record_compare(const record_t *a, const record_t *b);

/* Create an empty tree; NULL on allocation failure. */
store_t *store_create(void);

/* Copy one record into the tree; equal keys go right.
   Returns zero or -1; failure leaves the tree unchanged. */
int store_insert(store_t *store, const record_t *record);

/* Visit every record with this quantized key and return the match count.
   A NULL callback counts without visiting; a NULL store has no matches. */
size_t store_find(const store_t *store, float temperature,
                  store_visit_fn visit, void *context);

/* Visit records in key order; callbacks must not modify the store. */
void store_walk(const store_t *store, store_visit_fn visit, void *context);

/* Record count and longest root-to-leaf path in nodes; zero for NULL. */
size_t store_count(const store_t *store);
size_t store_height(const store_t *store);

/* Free every node and the store; NULL is allowed. */
void store_destroy(store_t *store);

#endif