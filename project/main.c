#include "aux.h"
#include "fsm.h"
#include "iom361_r4.h"
#include "report.h"
#include "sensor.h"
#include "store.h"
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCENARIO_MAX 1000

typedef struct
{
    long long tick;
    float temp_c;
    float rh_pct;
    uint32_t switches;
} scenario_line_t;

typedef struct
{
    time_t start;
    size_t count;
    scenario_line_t lines[SCENARIO_MAX];
} scenario_t;

static int parse_time(const char *text, time_t *result)
{
    char *end;
    errno = 0;

    intmax_t value = strtoimax(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0')
    {
        return -1;
    }

    time_t converted = (time_t)value;
    if ((intmax_t)converted != value)
    {
        return -1;
    }

    *result = converted;
    return 0;
}

/* Zero on success, a positive source line for bad input, -1 for an I/O error. */
static int scenario_load(const char *path, scenario_t *scenario)
{
    FILE *file = fopen(path, "r");
    if (file == NULL)
    {
        return -1;
    }

    scenario->count = 0;
    bool have_start = false;
    int line_number = 0;
    int rc = 0;
    char line[256];

    while (fgets(line, sizeof(line), file) != NULL)
    {
        line_number++;

        if (strchr(line, '\n') == NULL && !feof(file))
        {
            rc = line_number;
            break;
        }

        char *comment = strchr(line, '#');
        if (comment != NULL)
        {
            *comment = '\0';
        }

        char *text = line;
        while (isspace((unsigned char)*text))
        {
            text++;
        }

        if (*text == '\0')
        {
            continue;
        }

        char extra;

        if (!have_start)
        {
            char word[16];
            char number[64];

            if (sscanf(text, "%15s %63s %c", word, number, &extra) != 2
                || strcmp(word, "start") != 0
                || parse_time(number, &scenario->start) != 0)
            {
                rc = line_number;
                break;
            }

            have_start = true;
            continue;
        }

        scenario_line_t entry;
        unsigned switches;

        if (scenario->count == SCENARIO_MAX
            || sscanf(text, "%lld %f %f %x %c", &entry.tick, &entry.temp_c,
                      &entry.rh_pct, &switches, &extra) != 4
            || entry.tick < 0 || !isfinite(entry.temp_c) || !isfinite(entry.rh_pct)
            || (scenario->count == 0 && entry.tick != 0)
            || (scenario->count != 0
                && entry.tick <= scenario->lines[scenario->count - 1].tick))
        {
            rc = line_number;
            break;
        }

        entry.switches = switches;
        scenario->lines[scenario->count++] = entry;
    }

    if (ferror(file))
    {
        rc = -1;
    }
    else if (rc == 0 && (!have_start || scenario->count == 0))
    {
        rc = line_number + 1;
    }

    fclose(file);
    return rc;
}

static int replay(const scenario_t *scenario, bool report_mode,
                   time_t from, time_t to)
{
    long long last_tick = scenario->lines[scenario->count - 1].tick;
    intmax_t start = (intmax_t)scenario->start;

    if (start > INTMAX_MAX - last_tick
        || (intmax_t)(time_t)(start + last_tick) != start + last_tick)
    {
        fprintf(stderr, "scenario timestamp is out of range\n");
        return 1;
    }

    int io_rc;
    uint32_t *base = iom361_initialize(2, 3, &io_rc);

    if (base == NULL || io_rc != 0)
    {
        fprintf(stderr, "iom361 initialization failed: %d\n", io_rc);
        return 1;
    }

    iom361_set_display(false);

    store_t *store = store_create();
    aux_t *array = aux_create();
    int rc = 1;

    if (store == NULL || array == NULL)
    {
        fprintf(stderr, "allocation failed\n");
        goto cleanup;
    }

    fsm_t door;
    fsm_init(&door, scenario->start);
    size_t line = 0;

    for (long long tick = 0; ; tick++)
    {
        if (line + 1 < scenario->count && scenario->lines[line + 1].tick == tick)
        {
            line++;
        }

        const scenario_line_t *world = &scenario->lines[line];
        _iom361_set_sensor1(world->temp_c, world->rh_pct);
        _iom361_set_switches(world->switches);

        record_t record;
        if (sensor_read(base, (time_t)(start + tick), &record.reading) != 0)
        {
            fprintf(stderr, "sensor read failed\n");
            goto cleanup;
        }

        uint32_t switches = iom361_readReg(base, SWITCHES_REG, &io_rc);
        if (io_rc != 0)
        {
            fprintf(stderr, "switch read failed: %d\n", io_rc);
            goto cleanup;
        }

        fsm_update(&door, &record.reading, switches);

        iom361_writeReg(base, LEDS_REG, door.leds, &io_rc);
        if (io_rc != 0)
        {
            fprintf(stderr, "LED write failed: %d\n", io_rc);
            goto cleanup;
        }

        iom361_writeReg(base, RGB_LED_REG, fsm_rgb(door.state), &io_rc);
        if (io_rc != 0)
        {
            fprintf(stderr, "RGB write failed: %d\n", io_rc);
            goto cleanup;
        }

        record.state = door.state;
        record.status = fsm_status_pack(door.state, door.leds, door.fire_mode);

        if (store_insert(store, &record) != 0
            || aux_add(array, record.reading.temp_c) != 0)
        {
            fprintf(stderr, "record allocation failed\n");
            goto cleanup;
        }

        if (!report_mode)
        {
            char text[20];

            if (sensor_format_time(record.reading.t, text) != 0
                || printf("%s state=%s temp=%.1f rh=%.1f leds=0x%X status=0x%08X\n",
                          text, fsm_state_name(record.state), record.reading.temp_c,
                          record.reading.rh_pct, (unsigned)door.leds,
                          (unsigned)record.status) < 0)
            {
                fprintf(stderr, "trace output failed\n");
                goto cleanup;
            }
        }

        if (tick == last_tick)
        {
            break;
        }
    }

    if (report_mode)
    {
        if (report_print(store, from, to, stdout) != 0)
        {
            fprintf(stderr, "report failed\n");
            goto cleanup;
        }
    }
    else
    {
        float p90;
        size_t index;

        if (aux_percentile90(array, &p90) != 0
            || !aux_search(array, p90, &index)
            || printf("p90=%.1f index=%zu count=%zu\n",
                      p90, index, aux_count(array)) < 0)
        {
            fprintf(stderr, "percentile output failed\n");
            goto cleanup;
        }
    }

    if (fflush(stdout) != 0)
    {
        fprintf(stderr, "output flush failed\n");
        goto cleanup;
    }

    rc = 0;

cleanup:
    aux_destroy(array);
    store_destroy(store);
    return rc;
}

int main(int argc, char **argv)
{
    bool report_mode = argc == 5 && strcmp(argv[2], "--report") == 0;
    time_t from = 0;
    time_t to = 0;

    if ((argc != 2 && !report_mode)
        || (report_mode && (parse_time(argv[3], &from) != 0
                            || parse_time(argv[4], &to) != 0)))
    {
        fprintf(stderr, "usage: %s scenario.txt [--report t0 t1]\n", argv[0]);
        return 1;
    }

    scenario_t scenario;
    int rc = scenario_load(argv[1], &scenario);

    if (rc != 0)
    {
        fprintf(stderr, "cannot load %s: error %d\n", argv[1], rc);
        return 1;
    }

    return replay(&scenario, report_mode, from, to);
}