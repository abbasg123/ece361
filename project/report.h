#ifndef REPORT_H
#define REPORT_H

#include "store.h"
#include <stdio.h>
#include <time.h>

/* Print the inclusive UTC window in timestamp order through store.h only.
   Empty/reversed windows print "no readings".
   Returns zero, or -1 on failure. */
int report_print(const store_t *store, time_t from, time_t to, FILE *out);

#endif