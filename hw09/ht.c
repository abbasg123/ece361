#include "ht.h"

#include <stdlib.h>

struct node
{
    int key;
    size_t count;
    struct node *next;
};

struct ht
{
    struct node **buckets;   /* One linked-list head per bucket. */
    size_t nbuckets;
    size_t size;             /* Distinct keys, not total additions. */
};

ht_t *ht_create(size_t nbuckets)
{
    if (nbuckets == 0)
    {
        return NULL;
    }

    ht_t *t = malloc(sizeof *t);
    if (t == NULL)
    {
        return NULL;
    }

    t->buckets = calloc(nbuckets, sizeof *t->buckets);
    if (t->buckets == NULL)
    {
        free(t);
        return NULL;
    }

    t->nbuckets = nbuckets;
    t->size = 0;

    return t;
}

void ht_destroy(ht_t *t)
{
    if (t == NULL)
    {
        return;
    }

    for (size_t i = 0; i < t->nbuckets; i++)
    {
        struct node *current = t->buckets[i];
        while (current != NULL)
        {
            struct node *next = current->next;
            free(current);
            current = next;
        }
    }

    free(t->buckets);
    free(t);
}

int ht_add(ht_t *t, int key)
{
    if (t == NULL)
    {
        return -1;
    }

    size_t index = (size_t)key % t->nbuckets;
    struct node *current = t->buckets[index];

    while (current != NULL)
    {
        if (current->key == key)
        {
            current->count++;
            return 0;
        }

        current = current->next;
    }

    struct node *node = malloc(sizeof *node);
    if (node == NULL)
    {
        return -1;
    }

    /* Link the new key at the front after allocation succeeds. */
    node->key = key;
    node->count = 1;
    node->next = t->buckets[index];
    t->buckets[index] = node;
    t->size++;

    return 0;
}

size_t ht_count(const ht_t *t, int key)
{
    if (t == NULL)
    {
        return 0;
    }

    size_t index = (size_t)key % t->nbuckets;
    const struct node *current = t->buckets[index];

    while (current != NULL)
    {
        if (current->key == key)
        {
            return current->count;
        }

        current = current->next;
    }

    return 0;
}

size_t ht_size(const ht_t *t)
{
    if (t == NULL)
    {
        return 0;
    }

    return t->size;
}

size_t ht_longest_chain(const ht_t *t)
{
    if (t == NULL)
    {
        return 0;
    }

    size_t longest = 0;

    for (size_t i = 0; i < t->nbuckets; i++)
    {
        size_t length = 0;
        const struct node *current = t->buckets[i];

        while (current != NULL)
        {
            length++;
            current = current->next;
        }

        if (length > longest)
        {
            longest = length;
        }
    }

    return longest;
}
