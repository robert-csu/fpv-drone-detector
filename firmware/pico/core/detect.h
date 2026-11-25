#ifndef DETECT_H
#define DETECT_H

#include <stdint.h>

#include "config.h"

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
} detect_window_t;

typedef struct{
    detect_state_t state;
    uint32_t qualifying;
    int16_t history[SLOPE_WINDOWS];
    uint32_t history_n;
} detect_t;

void detect_init(detect_t *detect);

detect_state_t detect_step(detect_t *detect, const detect_window_t *window);

const char *detect_state_name(detect_state_t state);

#endif