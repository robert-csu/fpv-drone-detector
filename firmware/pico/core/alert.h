#ifndef ALERT_H
#define ALERT_H

#include "config.h"

#include <stdint.h>

typedef enum {
    TIER_NONE = 0,
    TIER_1, // rhythmic buzz: strong but not approaching
    TIER_2, // constant buzz, slow beep: rising
    TIER_3  // constant buzz, fast beep: rising fast
} alert_tier_t;

typedef struct {
    alert_tier_t tier;
    uint32_t lower; // windows in a row that asked for less than the current tier
    uint32_t steady; // windows spent buzzing for a signal that never rose
    int rose; // this alert has been rising at some point
    int32_t peak; // strongest level since it started rising, deci-dBm
    int silenced; // a steady signal that has had its buzz
    int32_t silenced_level;
    uint32_t gone; // windows the silenced signal has been missing
} alert_t;

void alert_init(alert_t *alert);

alert_tier_t alert_step(alert_t *alert, int alerting, int32_t slope_mdb, int32_t level_dbm10);

#endif