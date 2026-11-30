#ifndef BITS_H
#define BITS_H

#include <stdint.h>

/* Extract width bits at start; an invalid field returns zero. */
uint32_t get_field(uint32_t word, unsigned start, unsigned width);

/* Replace a field; an invalid field leaves word unchanged. */
uint32_t set_field(uint32_t word, unsigned start, unsigned width,
                   uint32_t value);

#endif