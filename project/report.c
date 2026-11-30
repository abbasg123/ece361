#include "report.h"
#include <stdint.h>
#include <stdlib.h>

typedef struct
{
    record_t *records;
    size_t count;
    time_t from;
    time_t to;
} window_t;

static void collect_record(const record_t *record, void *context)
{
    window_t *window = context;

    if (record->reading.t >= window->from && record->reading.t <= window->to)
    {
        window->records[window->count++] = *record;
    }
}

static int compare_time(const void *a, const void *b)
{
    const record_t *left = a;
    const record_t *right = b;

    return (left->reading.t > right->reading.t)
           - (left->reading.t < right->reading.t);
}

int report_print(const store_t *store, time_t from, time_t to, FILE *out)
{
    if (out == NULL)
    {
        return -1;
    }

    size_t count = store_count(store);
    if (from > to || count == 0)
    {
        return fprintf(out, "no readings\n") < 0 ? -1 : 0;
    }

    if (count > SIZE_MAX / sizeof(record_t))
    {
        return -1;
    }

    window_t window = {0};
    window.records = malloc(count * sizeof(*window.records));
    if (window.records == NULL)
    {
        return -1;
    }

    window.from = from;
    window.to = to;
    store_walk(store, collect_record, &window);

    qsort(window.records, window.count, sizeof(*window.records), compare_time);

    int rc = 0;
    if (window.count == 0 && fprintf(out, "no readings\n") < 0)
    {
        rc = -1;
    }

    for (size_t i = 0; i < window.count; i++)
    {
        const record_t *record = &window.records[i];
        char text[20];

        if (sensor_format_time(record->reading.t, text) != 0
            || fprintf(out, "%s state=%s temp=%.1f rh=%.1f\n",
                       text, fsm_state_name(record->state),
                       record->reading.temp_c, record->reading.rh_pct) < 0)
        {
            rc = -1;
            break;
        }
    }

    free(window.records);
    return rc;
}