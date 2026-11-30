#ifndef AUX_H
#define AUX_H

#include <stdbool.h>
#include <stddef.h>

typedef struct aux aux_t;

/* Create a sorted array with capacity four; NULL on allocation failure. */
aux_t *aux_create(void);

/* Insert a finite value in sorted order. Zero or -1; failure changes nothing. */
int aux_add(aux_t *array, float value);

/* Binary search for the first exact match.
   Failure leaves *index unchanged; index may be NULL. */
bool aux_search(const aux_t *array, float value, size_t *index);

/* Nearest-rank 90th percentile; zero on success, -1 on failure.
   Failure leaves *value unchanged. */
int aux_percentile90(const aux_t *array, float *value);

/* Number of values and allocated slots; zero for NULL. */
size_t aux_count(const aux_t *array);
size_t aux_capacity(const aux_t *array);

/* Free the values and the array; NULL is allowed. */
void aux_destroy(aux_t *array);

#endif