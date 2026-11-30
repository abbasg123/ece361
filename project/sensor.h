#ifndef SENSOR_H
#define SENSOR_H

#include <stdint.h>
#include <time.h>

typedef struct
{
    time_t t;
    float temp_c;
    float rh_pct;
} reading_t;

/* Read and round both measurements. Failure leaves *r unchanged.
   Returns zero, an iom361 error code, or -1 for a NULL r. */
int sensor_read(uint32_t *base, time_t now, reading_t *r);

/* Write UTC YYYY-MM-DD HH:MM:SS into at least 20 bytes.
   Returns zero on success, -1 on failure. */
int sensor_format_time(time_t now, char text[20]);

#endif