#include "aux.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

struct aux
{
    float *data;
    size_t count;
    size_t capacity;
};

aux_t *aux_create(void)
{
    aux_t *array = malloc(sizeof(*array));
    if (array == NULL)
    {
        return NULL;
    }

    array->data = malloc(4 * sizeof(*array->data));
    if (array->data == NULL)
    {
        free(array);
        return NULL;
    }

    array->count = 0;
    array->capacity = 4;
    return array;
}

int aux_add(aux_t *array, float value)
{
    if (array == NULL || !isfinite(value))
    {
        return -1;
    }

    if (array->count == array->capacity)
    {
        if (array->capacity > SIZE_MAX / 2 / sizeof(*array->data))
        {
            return -1;
        }

        size_t capacity = array->capacity * 2;
        float *temp = realloc(array->data, capacity * sizeof(*temp));
        if (temp == NULL)
        {
            return -1;
        }

        array->data = temp;
        array->capacity = capacity;
    }

    size_t i = array->count;
    while (i > 0 && array->data[i - 1] > value)
    {
        array->data[i] = array->data[i - 1];
        i--;
    }

    array->data[i] = value;
    array->count++;
    return 0;
}

bool aux_search(const aux_t *array, float value, size_t *index)
{
    if (array == NULL || !isfinite(value))
    {
        return false;
    }

    size_t low = 0;
    size_t high = array->count;

    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        if (array->data[middle] < value)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    if (low == array->count || array->data[low] != value)
    {
        return false;
    }

    if (index != NULL)
    {
        *index = low;
    }

    return true;
}

int aux_percentile90(const aux_t *array, float *value)
{
    if (array == NULL || value == NULL || array->count == 0)
    {
        return -1;
    }

    /* ceil(0.9 * n) = n - floor(n / 10), without multiplication overflow. */
    size_t rank = array->count - array->count / 10;
    *value = array->data[rank - 1];
    return 0;
}

size_t aux_count(const aux_t *array)
{
    return array == NULL ? 0 : array->count;
}

size_t aux_capacity(const aux_t *array)
{
    return array == NULL ? 0 : array->capacity;
}

void aux_destroy(aux_t *array)
{
    if (array != NULL)
    {
        free(array->data);
        free(array);
    }
}