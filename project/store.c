#include "store.h"
#include <math.h>
#include <stdlib.h>

typedef struct node
{
    record_t record;
    struct node *left;
    struct node *right;
} node_t;

struct store
{
    node_t *root;
    size_t count;
};

int record_compare(const record_t *a, const record_t *b)
{
    float ka = floorf(a->reading.temp_c * 2.0f);
    float kb = floorf(b->reading.temp_c * 2.0f);
    return (ka > kb) - (ka < kb);
}

store_t *store_create(void)
{
    return calloc(1, sizeof(store_t));
}

int store_insert(store_t *store, const record_t *record)
{
    if (store == NULL || record == NULL
        || !isfinite(record->reading.temp_c)
        || !isfinite(record->reading.rh_pct))
    {
        return -1;
    }

    node_t *current = store->root;
    node_t *parent = NULL;
    int comparison = 0;

    while (current != NULL)
    {
        parent = current;
        comparison = record_compare(record, &current->record);
        current = comparison < 0 ? current->left : current->right;
    }

    node_t *node = malloc(sizeof(*node));
    if (node == NULL)
    {
        return -1;
    }

    node->record = *record;
    node->left = NULL;
    node->right = NULL;

    if (parent == NULL)
    {
        store->root = node;
    }
    else if (comparison < 0)
    {
        parent->left = node;
    }
    else
    {
        parent->right = node;
    }

    store->count++;
    return 0;
}

static size_t find_nodes(const node_t *node, const record_t *key,
                         store_visit_fn visit, void *context)
{
    if (node == NULL)
    {
        return 0;
    }

    int comparison = record_compare(key, &node->record);
    if (comparison < 0)
    {
        return find_nodes(node->left, key, visit, context);
    }

    if (comparison > 0)
    {
        return find_nodes(node->right, key, visit, context);
    }

    if (visit != NULL)
    {
        visit(&node->record, context);
    }

    return 1 + find_nodes(node->right, key, visit, context);
}

size_t store_find(const store_t *store, float temperature,
                  store_visit_fn visit, void *context)
{
    if (store == NULL || !isfinite(temperature))
    {
        return 0;
    }

    record_t key = {0};
    key.reading.temp_c = temperature;
    return find_nodes(store->root, &key, visit, context);
}

static void walk_nodes(const node_t *node, store_visit_fn visit, void *context)
{
    if (node != NULL)
    {
        walk_nodes(node->left, visit, context);
        visit(&node->record, context);
        walk_nodes(node->right, visit, context);
    }
}

void store_walk(const store_t *store, store_visit_fn visit, void *context)
{
    if (store != NULL && visit != NULL)
    {
        walk_nodes(store->root, visit, context);
    }
}

size_t store_count(const store_t *store)
{
    return store == NULL ? 0 : store->count;
}

static size_t node_height(const node_t *node)
{
    if (node == NULL)
    {
        return 0;
    }

    size_t left = node_height(node->left);
    size_t right = node_height(node->right);
    return 1 + (left > right ? left : right);
}

size_t store_height(const store_t *store)
{
    return store == NULL ? 0 : node_height(store->root);
}

static void destroy_nodes(node_t *node)
{
    if (node != NULL)
    {
        destroy_nodes(node->left);
        destroy_nodes(node->right);
        free(node);
    }
}

void store_destroy(store_t *store)
{
    if (store != NULL)
    {
        destroy_nodes(store->root);
        free(store);
    }
}