#include "aux.h"
#include "bits.h"
#include "fsm.h"
#include "iom361_r4.h"
#include "report.h"
#include "sensor.h"
#include "store.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed;
static int failed;

static void check(bool condition, const char *name)
{
    printf("%s %s\n", condition ? "PASS" : "FAIL", name);

    if (condition)
    {
        passed++;
    }
    else
    {
        failed++;
    }
}

static record_t make_record(time_t t, float temperature)
{
    record_t record = {0};
    record.reading = (reading_t){t, temperature, 45.0f};
    record.state = CLOSED;
    return record;
}

static void test_sensor(void)
{
    int rc;
    uint32_t *base = iom361_initialize(2, 3, &rc);

    check(base != NULL && rc == 0, "sensor initialization");
    if (base == NULL)
    {
        return;
    }

    const float temperatures[] = {0.0f, 100.0f, 57.0f, 45.0f, -12.3f};
    reading_t r = {0};

    for (size_t i = 0; i < sizeof(temperatures) / sizeof(temperatures[0]); i++)
    {
        _iom361_set_sensor1(temperatures[i], 45.6f);

        check(sensor_read(base, 123, &r) == 0
              && fabsf(r.temp_c - temperatures[i]) < 0.01f
              && fabsf(r.rh_pct - 45.6f) < 0.01f && r.t == 123,
              "sensor conversion, rounding and timestamp");
    }

    base[TEMP_REG / sizeof(*base)] |= 0xFFF00000u;
    base[HUMID_REG / sizeof(*base)] |= 0xFFF00000u;

    check(sensor_read(base, 123, &r) == 0 && fabsf(r.temp_c + 12.3f) < 0.01f,
          "sensor ignores bits above 19");

    reading_t saved = r;
    uint32_t wrong_base = 0;

    check(sensor_read(&wrong_base, 999, &r) != 0
          && r.t == saved.t && r.temp_c == saved.temp_c && r.rh_pct == saved.rh_pct,
          "failed sensor read changes nothing");

    check(sensor_read(base, 0, NULL) == -1, "sensor NULL output");

    _iom361_set_switches(0xFFFFFFFFu);

    check(iom361_readReg(base, SWITCHES_REG, &rc) == 3u && rc == 0,
          "only the two configured switches are visible");
}

static void test_clock(void)
{
    const time_t times[] =
    {
        1791273600, 1791273659, 1791331199,
        1791331200, 1803859199, 1803859200
    };

    const char *expected[] =
    {
        "2026-10-06 08:00:00", "2026-10-06 08:00:59",
        "2026-10-06 23:59:59", "2026-10-07 00:00:00",
        "2027-02-28 23:59:59", "2027-03-01 00:00:00"
    };

    char text[20];

    for (size_t i = 0; i < sizeof(times) / sizeof(times[0]); i++)
    {
        check(sensor_format_time(times[i], text) == 0
              && strcmp(text, expected[i]) == 0,
              "UTC clock boundary");
    }
}

static void update(fsm_t *door, time_t now, float temp, float rh, uint32_t sw)
{
    reading_t r = {now, temp, rh};
    fsm_update(door, &r, sw);
}

static void start_closing(fsm_t *door)
{
    fsm_init(door, 0);
    update(door, 0, 21, 45, 1);
    update(door, 3, 21, 45, 0);
    update(door, 8, 21, 45, 0);
}

static void test_fsm(void)
{
    const state_t expected[N_STATES][N_EVENTS] =
    {
        {CLOSED, OPENING, CLOSED, CLOSED, CLOSED, OPENING, CLOSED},
        {OPENING, OPENING, OPENING, HELD_OPEN, OPENING, OPENING, SAFETY_STOP},
        {HELD_OPEN, HELD_OPEN, CLOSING, HELD_OPEN, HELD_OPEN, HELD_OPEN, HELD_OPEN},
        {CLOSING, OPENING, CLOSING, CLOSED, SAFETY_STOP, OPENING, SAFETY_STOP},
        {SAFETY_STOP, SAFETY_STOP, SAFETY_STOP, OPENING, SAFETY_STOP, OPENING, SAFETY_STOP}
    };

    bool table_ok = true;

    for (int s = 0; s < N_STATES; s++)
    {
        for (int e = 0; e < N_EVENTS; e++)
        {
            action_t action;
            table_ok = table_ok
                       && fsm_step((state_t)s, (event_t)e, &action) == expected[s][e];
        }
    }

    check(table_ok, "every transition table entry");

    action_t action = A_OPEN;
    check(fsm_step(CLOSED, (event_t)-1, &action) == CLOSED && action == A_NONE,
          "invalid event preserves state");

    fsm_t door;
    fsm_init(&door, 0);
    update(&door, 0, 21, 45, 1);
    update(&door, 2, 21, 45, 0);
    check(door.state == OPENING && door.leds == 1, "opening before deadline");

    update(&door, 3, 21, 45, 0);
    check(door.state == HELD_OPEN && door.leds == 0, "opening takes three ticks");

    update(&door, 7, 21, 45, 0);
    check(door.state == HELD_OPEN, "hold before deadline");

    update(&door, 8, 21, 45, 0);
    check(door.state == CLOSING && door.leds == 2, "five-tick hold");

    update(&door, 10, 21, 45, 0);
    check(door.state == CLOSING, "closing before deadline");

    update(&door, 11, 21, 45, 0);
    check(door.state == CLOSED && door.leds == 0, "closing takes three ticks");

    start_closing(&door);
    update(&door, 9, 21, 45, 2);
    check(door.state == SAFETY_STOP && door.leds == 0, "beam stops closing motor");

    update(&door, 10, 21, 45, 0);
    check(door.state == SAFETY_STOP, "safety stop before deadline");

    update(&door, 11, 21, 45, 0);
    check(door.state == OPENING, "safety stop lasts two ticks");

    update(&door, 14, 21, 45, 2);
    update(&door, 20, 21, 45, 2);
    check(door.state == HELD_OPEN, "blocked beam prevents closing");

    update(&door, 21, 21, 45, 0);
    update(&door, 25, 21, 45, 0);
    check(door.state == HELD_OPEN, "beam clearing starts a fresh hold");

    update(&door, 26, 21, 45, 0);
    check(door.state == CLOSING, "close after five clear ticks");

    start_closing(&door);
    update(&door, 9, 21, 45, 1);
    check(door.state == OPENING, "motion during closing reverses direction");

    start_closing(&door);
    update(&door, 9, 21, 45, 3);
    check(door.state == SAFETY_STOP, "beam has priority over motion");

    update(&door, 10, 57, 45, 3);
    check(door.state == OPENING && door.fire_mode && door.leds == 5,
          "fire overrides safety stop");

    fsm_init(&door, 0);
    update(&door, 0, 56.9f, 45, 0);
    check(!door.fire_mode && door.state == CLOSED, "below fire threshold");

    update(&door, 1, 57, 45, 0);
    update(&door, 4, 57, 45, 0);
    check(door.state == HELD_OPEN && door.fire_mode, "fire opens fully");

    update(&door, 5, 45, 45, 0);
    check(door.fire_mode && door.state == HELD_OPEN, "fire remains active at 45");

    update(&door, 6, 44.9f, 45, 0);
    update(&door, 10, 44.9f, 45, 0);
    check(!door.fire_mode && door.state == HELD_OPEN,
          "fire clearing restarts hold");

    update(&door, 11, 44.9f, 45, 0);
    check(door.state == CLOSING, "normal operation resumes after fire");

    fsm_init(&door, 0);
    update(&door, 0, 21, 45, 1);
    update(&door, 1, 21, 19.9f, 0);
    update(&door, 2, 21, 19.9f, 0);
    check(door.state == SAFETY_STOP && door.leds == 0,
          "unsafe humidity stops movement");

    update(&door, 3, 21, 20, 0);
    update(&door, 4, 21, 20, 0);
    check(door.state == SAFETY_STOP, "recovery begins a two-tick wait");

    update(&door, 5, 21, 20, 0);
    check(door.state == OPENING, "environmental recovery reopens");

    const float limits[][2] =
    {
        {0, 20}, {50, 80}, {-0.1f, 45},
        {50.1f, 45}, {21, 19.9f}, {21, 80.1f}
    };

    for (size_t i = 0; i < sizeof(limits) / sizeof(limits[0]); i++)
    {
        fsm_init(&door, 0);
        update(&door, 0, limits[i][0], limits[i][1], 1);

        check(door.state == (i < 2 ? OPENING : CLOSED)
              && door.unsafe == (i >= 2),
              "normal safety range boundaries");
    }

    bool distinct = true;

    for (int i = 0; i < N_STATES; i++)
    {
        for (int j = i + 1; j < N_STATES; j++)
        {
            distinct = distinct && fsm_rgb((state_t)i) != fsm_rgb((state_t)j);
        }
    }

    check(distinct, "each state has a distinct RGB color");
}

static void test_status(void)
{
    bool correct = true;

    for (int s = 0; s < N_STATES; s++)
    {
        for (uint32_t leds = 0; leds < 8; leds++)
        {
            for (int fire = 0; fire < 2; fire++)
            {
                state_t decoded;
                uint32_t decoded_leds;
                bool decoded_fire;

                uint32_t word = fsm_status_pack((state_t)s, leds, fire != 0);
                fsm_status_unpack(word, &decoded, &decoded_leds, &decoded_fire);

                correct = correct && decoded == (state_t)s
                          && decoded_leds == leds
                          && decoded_fire == (fire != 0)
                          && (word & ~0x7Fu) == 0;
            }
        }
    }

    check(correct, "all status fields round-trip and unused bits stay zero");

    check(get_field(0x12345678u, 8, 8) == 0x56u, "extract a field");

    check(set_field(0xFFFF0000u, 4, 4, 5) == 0xFFFF0050u,
          "preserve unrelated bits");

    check(set_field(0, 0, 32, UINT32_MAX) == UINT32_MAX
          && get_field(UINT32_MAX, 0, 32) == UINT32_MAX,
          "full-width field");

    check(set_field(7, 31, 2, 0) == 7 && get_field(7, 32, 1) == 0,
          "invalid field avoids invalid shifts");
}

typedef struct
{
    record_t records[128];
    size_t count;
} collected_t;

static void collect(const record_t *record, void *context)
{
    collected_t *result = context;

    if (result->count < 128)
    {
        result->records[result->count++] = *record;
    }
}

static void test_store(void)
{
    record_t a = make_record(100, 21.2f);
    record_t b = make_record(101, 21.4f);

    check(record_compare(&a, &b) == 0, "same half-degree bin");

    b.reading.temp_c = 21.5f;
    check(record_compare(&a, &b) < 0 && record_compare(&b, &a) > 0,
          "neighboring bins and exact boundary");

    a.reading.temp_c = -0.1f;
    b.reading.temp_c = -0.4f;
    check(record_compare(&a, &b) == 0, "negative half-degree bin");

    store_t *store = store_create();

    check(store != NULL && store_count(store) == 0 && store_height(store) == 0,
          "empty store");

    if (store == NULL)
    {
        return;
    }

    a = make_record(100, 21.2f);
    check(store_insert(store, &a) == 0 && store_count(store) == 1
          && store_height(store) == 1, "insert first record");

    b = make_record(101, 21.9f);
    store_insert(store, &b);

    b = make_record(102, 21.4f);
    store_insert(store, &b);

    collected_t found = {0};

    check(store_find(store, 21.3f, collect, &found) == 2
          && found.count == 2
          && found.records[0].reading.t == 100
          && found.records[1].reading.t == 102,
          "find every duplicate record");

    check(store_find(store, 30, NULL, NULL) == 0, "missing tree key");

    collected_t walked = {0};
    store_walk(store, collect, &walked);

    bool ordered = walked.count == 3;
    for (size_t i = 1; i < walked.count; i++)
    {
        ordered = ordered
                  && record_compare(&walked.records[i - 1],
                                    &walked.records[i]) <= 0;
    }

    check(ordered, "in-order traversal follows quantized keys");
    store_destroy(store);

    store = store_create();
    if (store == NULL)
    {
        check(false, "create growth tree");
        return;
    }

    bool inserted = true;

    for (int i = 0; i < 100; i++)
    {
        a = make_record(i, (float)i);
        inserted = inserted && store_insert(store, &a) == 0;

        if (i == 0 || i == 1)
        {
            check(store_count(store) == (size_t)i + 1
                  && store_height(store) == (size_t)i + 1,
                  "tree size/height after 1 and 2 inserts");
        }
    }

    check(inserted && store_count(store) == 100 && store_height(store) == 100,
          "tree size/height after 100 sorted inserts");

    store_destroy(store);
    store_destroy(store_create());
    store_destroy(NULL);

    check(store_count(NULL) == 0 && store_height(NULL) == 0
          && store_insert(NULL, &a) == -1,
          "store empty destruction and NULL arguments");
}

static void test_aux(void)
{
    aux_t *array = aux_create();

    check(array != NULL && aux_capacity(array) == 4 && aux_count(array) == 0,
          "array starts empty with four slots");

    if (array == NULL)
    {
        return;
    }

    size_t index = 99;
    float value = -1;

    check(!aux_search(array, 10, &index) && index == 99,
          "search empty array leaves index alone");

    check(aux_percentile90(array, &value) == -1 && value == -1,
          "empty percentile leaves output alone");

    const float values[] = {20, 10, 30, 25, 15};
    bool added = true;

    for (size_t i = 0; i < 5; i++)
    {
        added = added && aux_add(array, values[i]) == 0;
    }

    check(added && aux_count(array) == 5 && aux_capacity(array) == 8,
          "fifth insertion doubles capacity");

    check(aux_search(array, 10, &index) && index == 0, "search first value");
    check(aux_search(array, 30, &index) && index == 4, "search last value");

    check(!aux_search(array, 22, NULL) && !aux_search(array, 0, NULL)
          && !aux_search(array, 40, NULL),
          "search absent, below and above values");

    aux_add(array, 10);
    check(aux_search(array, 10, &index) && index == 0, "search first duplicate");

    check(aux_add(array, NAN) == -1 && aux_count(array) == 6,
          "reject non-finite array value");

    aux_destroy(array);

    array = aux_create();
    if (array == NULL)
    {
        check(false, "create percentile array");
        return;
    }

    for (int i = 10; i >= 1; i--)
    {
        aux_add(array, (float)i);
    }

    check(aux_percentile90(array, &value) == 0 && value == 9,
          "nearest-rank percentile");

    aux_destroy(array);

    array = aux_create();
    if (array == NULL)
    {
        check(false, "create large array");
        return;
    }

    added = true;

    for (int i = 999; i >= 0; i--)
    {
        added = added && aux_add(array, (float)i) == 0;
    }

    for (size_t i = 0; i < 1000; i++)
    {
        added = added && aux_search(array, (float)i, &index) && index == i;
    }

    check(added && aux_count(array) == 1000 && aux_capacity(array) == 1024,
          "1000 insertions preserve sorted values through growth");

    aux_destroy(array);
    aux_destroy(NULL);

    check(aux_count(NULL) == 0 && aux_capacity(NULL) == 0
          && !aux_search(NULL, 1, NULL) && aux_add(NULL, 1) == -1,
          "array NULL arguments");
}

static bool capture_report(const store_t *store, time_t from, time_t to,
                            char *text, size_t size)
{
    FILE *out = tmpfile();
    if (out == NULL)
    {
        return false;
    }

    int rc = report_print(store, from, to, out);
    rewind(out);

    size_t count = fread(text, 1, size - 1, out);
    text[count] = '\0';

    bool ok = rc == 0 && !ferror(out);
    fclose(out);
    return ok;
}

static void test_report(void)
{
    store_t *store = store_create();

    if (store == NULL)
    {
        check(false, "create report store");
        return;
    }

    char text[1024];

    check(capture_report(store, 0, 100, text, sizeof(text))
          && strcmp(text, "no readings\n") == 0,
          "report empty store");

    record_t a = make_record(100, 30);
    store_insert(store, &a);

    a = make_record(102, 10);
    store_insert(store, &a);

    a = make_record(101, 20);
    store_insert(store, &a);

    check(capture_report(store, 100, 102, text, sizeof(text))
          && strcmp(text,
             "1970-01-01 00:01:40 state=CLOSED temp=30.0 rh=45.0\n"
             "1970-01-01 00:01:41 state=CLOSED temp=20.0 rh=45.0\n"
             "1970-01-01 00:01:42 state=CLOSED temp=10.0 rh=45.0\n") == 0,
          "report includes both endpoints in timestamp order");

    check(capture_report(store, 103, 102, text, sizeof(text))
          && strcmp(text, "no readings\n") == 0,
          "report reversed window");

    check(capture_report(store, 0, 99, text, sizeof(text))
          && strcmp(text, "no readings\n") == 0,
          "report window before first reading");

    check(capture_report(store, 103, 104, text, sizeof(text))
          && strcmp(text, "no readings\n") == 0,
          "report empty window");

    store_destroy(store);
}

static bool files_equal(const char *left, const char *right)
{
    FILE *a = fopen(left, "rb");
    FILE *b = fopen(right, "rb");

    if (a == NULL || b == NULL)
    {
        if (a != NULL)
        {
            fclose(a);
        }

        if (b != NULL)
        {
            fclose(b);
        }

        return false;
    }

    int x;
    int y;

    do
    {
        x = fgetc(a);
        y = fgetc(b);
    } while (x == y && x != EOF);

    bool equal = x == y && !ferror(a) && !ferror(b);

    fclose(a);
    fclose(b);
    return equal;
}

static void test_scenarios(void)
{
    const char *names[] =
    {
        "normal", "growth", "thresholds", "fire", "unexpected", "midnight"
    };

    char command[256];
    char expected[128];

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    {
        snprintf(command, sizeof(command),
                 "./door scenarios/%s.txt > tests/actual.txt", names[i]);

        snprintf(expected, sizeof(expected),
                 "scenarios/%s.expected", names[i]);

        check(system(command) == 0
              && files_equal("tests/actual.txt", expected), names[i]);
    }

    check(system("./door scenarios/report.txt --report 1791273603 1791273626 > tests/actual.txt") == 0
          && files_equal("tests/actual.txt", "scenarios/report.expected"),
          "30-reading report scenario");

    check(system("./door scenarios/report.txt --report 1791273600 1791273599 > tests/actual.txt") == 0
          && files_equal("tests/actual.txt", "scenarios/empty.expected"),
          "reversed report scenario");

    check(system("./door scenarios/report.txt --report 0 1 > tests/actual.txt") == 0
          && files_equal("tests/actual.txt", "scenarios/empty.expected"),
          "empty report scenario");

    const char *invalid[] =
    {
        "0 21 45 0x0\n",
        "start 1791273600\n0 21 0x0\n",
        "start 1791273600\n0 21 45 0x0\n0 22 45 0x0\n"
    };

    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++)
    {
        FILE *file = fopen("tests/invalid.txt", "w");

        if (file == NULL)
        {
            check(false, "create invalid scenario");
            continue;
        }

        fputs(invalid[i], file);
        fclose(file);

        check(system("./door tests/invalid.txt > tests/actual.txt 2>/dev/null") != 0,
              "reject malformed scenario");
    }

    remove("tests/actual.txt");
    remove("tests/invalid.txt");
}

int main(void)
{
    test_sensor();
    test_clock();
    test_fsm();
    test_status();
    test_store();
    test_aux();
    test_report();
    test_scenarios();

    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}