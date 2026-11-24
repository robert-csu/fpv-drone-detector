#include "trend.h"

#include <stddef.h>
#include <stdint.h>

int ls_slope_mdb_per_s(const int16_t *data, size_t n, int32_t *out) {
    if (!data || n < 2 || !out) {
        return 0;
    }

    int64_t cnt = (int64_t)n;
    int64_t sum_x = 0;
    int64_t sum_y = 0;
    int64_t sum_xy = 0;
    int64_t sum_x2 = 0;

    for (size_t i = 0; i < n; i++) {
        int64_t x = (int64_t)i;
        int64_t y = (int64_t)data[i];

        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
    }

    int64_t denom = cnt * sum_x2 - sum_x * sum_x;
    if (denom == 0) {
        return 0;
    }

    int64_t num = cnt * sum_xy - sum_x * sum_y;
    int64_t scaled = 1000 * num;
    int64_t slope = (scaled + (scaled >= 0 ? denom / 2 : -denom / 2)) / denom;

    if (slope > INT32_MAX || slope < INT32_MIN) {
        return 0;
    }

    *out = (int32_t)slope;
    return 1;
}
