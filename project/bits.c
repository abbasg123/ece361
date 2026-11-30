#include "bits.h"

uint32_t get_field(uint32_t word, unsigned start, unsigned width)
{
    if (start >= 32 || width == 0 || width > 32 - start)
    {
        return 0;
    }

    uint32_t mask = width == 32 ? UINT32_MAX : (1u << width) - 1u;
    return (word >> start) & mask;
}

uint32_t set_field(uint32_t word, unsigned start, unsigned width,
                   uint32_t value)
{
    if (start >= 32 || width == 0 || width > 32 - start)
    {
        return word;
    }

    uint32_t mask = width == 32 ? UINT32_MAX : (1u << width) - 1u;
    return (word & ~(mask << start)) | ((value & mask) << start);
}