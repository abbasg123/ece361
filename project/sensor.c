#include "sensor.h"
#include "iom361_r4.h"
#include <math.h>
#include <stddef.h>

int sensor_read(uint32_t *base, time_t now, reading_t *r)
{
    if (r == NULL)
    {
        return -1;
    }

    int rc;
    uint32_t raw_temp = iom361_readReg(base, TEMP_REG, &rc);
    if (rc != 0)
    {
        return rc;
    }

    uint32_t raw_rh = iom361_readReg(base, HUMID_REG, &rc);
    if (rc != 0)
    {
        return rc;
    }

    reading_t result;
    result.t = now;
    result.temp_c = (raw_temp & 0xFFFFFu) / 1048576.0f * 200.0f - 50.0f;
    result.rh_pct = (raw_rh & 0xFFFFFu) / 1048576.0f * 100.0f;
    result.temp_c = roundf(result.temp_c * 10.0f) / 10.0f;
    result.rh_pct = roundf(result.rh_pct * 10.0f) / 10.0f;

    *r = result;
    return 0;
}

int sensor_format_time(time_t now, char text[20])
{
    if (text == NULL)
    {
        return -1;
    }

    struct tm *utc = gmtime(&now);
    if (utc == NULL || strftime(text, 20, "%Y-%m-%d %H:%M:%S", utc) == 0)
    {
        return -1;
    }

    return 0;
}