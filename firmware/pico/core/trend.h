#ifndef TREND_H
#define TREND_H

#include <stddef.h>
#include <stdint.h>

int ls_slope_mdb_per_s(const int16_t *y, size_t n, int32_t *out);

#endif