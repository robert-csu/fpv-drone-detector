#ifndef DETECT_H
#define DETECT_H

#include <stdint.h>

#include "config.h"
#include "baseline.h"
#include "wobble.h"

typedef enum{
    DETECT_IDLE = 0,
    DETECT_WATCH,
    DETECT_ALERT,
    DETECT_DEGRADED
} detect_state_t;

typedef struct{
    uint32_t t_ms;
    uint32_t n_blocks;
    uint16_t front_mean; // window mean, ADC counts, front sector
    uint16_t back_mean; // window mean, ADC counts, back sector
    uint16_t front_gap_permille;
    uint16_t back_gap_permille;
    uint16_t front_quiet; // level between bursts, ADC counts, 0 = not measured
    uint16_t back_quiet;
    uint16_t front_flat; // 1 = no noise at all in this window, set by the window builder
    uint16_t back_flat;
    uint16_t front_fault; // 1 = sector is DEGRADED and must be ignored, set by health_apply()
    uint16_t back_fault;

} detect_window_t;

typedef struct{
    baseline_t baseline;
    int16_t history[SLOPE_WINDOWS];
    uint32_t history_n;
    wobble_t wobble;
    int32_t level; // last level seen, deci-dBm
    int32_t slope; // last 5 s slope in mdB/s, 0 until there is enough history
} sector_t;

typedef struct{
    detect_state_t state;
    uint32_t qualifying;
    sector_t front;
    sector_t back;
    sector_t front_quiet; // the same rules, fed the quiet level
    sector_t back_quiet;
    int32_t level; // strongest level in the last usable window, deci-dBm
    int32_t slope; // fastest rise among the sectors that qualified, mdB/s
    uint32_t confirm; // qualifying windows needed for ALERT
} detect_t;


void detect_init(detect_t *detect);

void detect_set_imu_lost(detect_t *detect, int lost);

detect_state_t detect_step(detect_t *detect, const detect_window_t *window);

const char *detect_state_name(detect_state_t state);

uint16_t detect_duty_threshold(const sector_t *sector);


#endif