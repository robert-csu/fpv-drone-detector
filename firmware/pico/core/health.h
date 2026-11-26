#ifndef HEALTH_H
#define HEALTH_H

#include "config.h"
#include "detect.h"

#include <stdint.h>

#define HEALTH_FRONT_CHANGED 1
#define HEALTH_BACK_CHANGED 2

typedef enum {
    HEALTH_OK = 0,
    HEALTH_LOW,    // dead, unplugged or stuck near 0
    HEALTH_RAILED, // stuck at the top
    HEALTH_FLAT    // not even noise
} health_reason_t;

typedef struct {
    health_reason_t reason; // why the sector is DEGRADED, HEALTH_OK while it is trusted
    uint32_t run; // windows in a row that disagree with the current verdict
} sector_health_t;

typedef struct {
    sector_health_t front;
    sector_health_t back;
} health_t;

const char *health_reason_name(health_reason_t reason);

health_reason_t health_classify(uint16_t mean, int flat);

void health_sector_init(sector_health_t *health);

int health_sector_update(sector_health_t *health, uint16_t mean, int flat);

void health_init(health_t *health);

int health_apply(health_t *health, detect_window_t *window);

#endif