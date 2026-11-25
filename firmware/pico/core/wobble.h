#ifndef WOBBLE_H
#define WOBBLE_H

#include "config.h"

#include <stdint.h>

#define WOBBLE_SCALE 1000

typedef struct {
    int16_t lag[WOBBLE_LAG_WINDOWS]; // the last 15 s of levels, deci-dBm
    uint32_t next; // slot for the next level
    uint32_t count; // levels held, up to WOBBLE_LAG_WINDOWS
    int32_t avg; // usual level
    int32_t dev; // usual distance from avg
    uint32_t learned; // values learned, stops at WOBBLE_AVERAGE_WINDOWS
} wobble_t;

void wobble_init(wobble_t *wobble);

void wobble_update(wobble_t *wobble, int32_t level_dbm10, int learn);

int32_t wobble_recent_dbm10(const wobble_t *wobble);

int wobble_ready(const wobble_t *wobble);

int32_t wobble_threshold_dbm10(const wobble_t *wobble);

#endif