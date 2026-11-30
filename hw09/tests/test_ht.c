    #include "ht.h"

#include <stdio.h>
#include <stdlib.h>

/* Prints one result and returns the number of failures to add. */
static int report(const char *name, int passed)
{
    if (passed)
    {
        printf("PASS: %s\n", name);
        return 0;
    }

    printf("FAIL: %s\n", name);
    return 1;
}

static int test_zero_buckets(void)
{
    ht_t *t = ht_create(0);
    int passed = (t == NULL);

    ht_destroy(t);
    return passed;
}

static int test_empty_table(void)
{
    ht_t *t = ht_create(10);
    if (t == NULL)
    {
        return 0;
    }

    int passed = (ht_size(t) == 0 &&
                  ht_count(t, 5) == 0 &&
                  ht_longest_chain(t) == 0);

    ht_destroy(t);
    return passed;
}

static int test_repeated_key(void)
{
    ht_t *t = ht_create(10);
    if (t == NULL)
    {
        return 0;
    }

    for (int i = 0; i < 3; i++)
    {
        if (ht_add(t, 5) != 0)
        {
            ht_destroy(t);
            return 0;
        }
    }

    int passed = (ht_count(t, 5) == 3 &&
                  ht_size(t) == 1 &&
                  ht_longest_chain(t) == 1);
ht_destroy(t);
    return passed;
}

static int test_collisions(void)
{
    ht_t *t = ht_create(10);
    if (t == NULL)
    {
        return 0;
    }

    if (ht_add(t, 5) != 0 || ht_add(t, 15) != 0 || ht_add(t, 5) != 0)
    {
        ht_destroy(t);
        return 0;
    }

    int passed = (ht_count(t, 5) == 2 &&
                  ht_count(t, 15) == 1 &&
                  ht_count(t, 25) == 0 &&
                  ht_size(t) == 2 &&
                  ht_longest_chain(t) == 2);

    ht_destroy(t);
    return passed;
}

/* Checks each count and the longest chain, then destroys the full table. */
static int test_distribution(size_t nbuckets, int step, size_t expected_longest)
{
    ht_t *t = ht_create(nbuckets);
    if (t == NULL)
    {
        return 0;
    }

    for (int i = 1; i <= 1000; i++)
    {
        if (ht_add(t, i * step) != 0)
        {
            ht_destroy(t);
            return 0;
        }
    }

    int passed = (ht_size(t) == 1000 &&
                  ht_longest_chain(t) == expected_longest);

    for (int i = 1; i <= 1000; i++)
    {
        if (ht_count(t, i * step) != 1)
        {
            passed = 0;
            break;
        }
    }

    ht_destroy(t);
    return passed;
}

static int test_zero_key(void)
{
    ht_t *t = ht_create(10);
    if (t == NULL)
    {
        return 0;
    }

    if (ht_add(t, 0) != 0)
    {
        ht_destroy(t);
        return 0;
    }

    int passed = (ht_count(t, 0) == 1 &&
                  ht_size(t) == 1 &&
                  ht_longest_chain(t) == 1);

    ht_destroy(t);
    return passed;
}

static int test_null_arguments(void)
{
    ht_destroy(NULL);

    return (ht_add(NULL, 5) == -1 &&
            ht_count(NULL, 5) == 0 &&
            ht_size(NULL) == 0 &&
            ht_longest_chain(NULL) == 0);
}

int main(void)
{
    int failures = 0;

    failures += report("zero buckets", test_zero_buckets());
    failures += report("empty table", test_empty_table());
    failures += report("one key added three times", test_repeated_key());
    failures += report("colliding keys and absent key", test_collisions());
    failures += report("1..1000, 10 buckets, longest chain 100",
                       test_distribution(10, 1, 100));
    failures += report("1..1000, 1000 buckets, longest chain 1",
                       test_distribution(1000, 1, 1));
    failures += report("10..10000 by 10, 1000 buckets, longest chain 10",
                       test_distribution(1000, 10, 10));
    failures += report("10..10000 by 10, 1009 buckets, longest chain 1",
                       test_distribution(1009, 10, 1));
    failures += report("key zero", test_zero_key());
    failures += report("NULL arguments", test_null_arguments());

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}