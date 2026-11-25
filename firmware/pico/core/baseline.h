#ifndef BASELINE_H
#define BASELINE_H

#include "config.h"

#include <stdint.h>

typedef struct {
    int32_t level_mdb; // current estimate in milli-dB (deci-dBm * 100)
    int32_t warmup_sum; // sum of the warm-up levels, deci-dBm
    uint32_t warmup_n; // windows seen so far, stops at BASELINE_WARMUP_WINDOWS
} baseline_t;


void baseline_init(baseline_t *baseline);

void baseline_update(baseline_t *baseline, int32_t level_dbm10);

int baseline_ready(const baseline_t *baseline);

int32_t baseline_dbm10(const baseline_t *baseline);

#endif
