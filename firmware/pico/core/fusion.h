#ifndef FUSION_H
#define FUSION_H

#include "alert.h"
#include "config.h"

#include <stdint.h>

#define FUSION_SLOTS (FUSION_HISTORY_SECONDS + 2)

typedef struct {
    int32_t second_max[FUSION_SLOTS]; // strongest level in each past second, deci-dBm
    uint32_t windows;
    int32_t before_turn; // strongest level before the turn
    uint32_t turn_hold; // windows left in which a new alert may be the turn's doing
    int was_turned;
    int blame_turn; // the current alert began after a turn
    int blame_walk; // the current alert began while walking
    alert_tier_t last;
} fusion_t;

void fusion_init(fusion_t *fusion);

alert_tier_t fusion_step(fusion_t *fusion, alert_tier_t tier, int32_t level_dbm10, int32_t slope_mdb, int walking, int turned);

#endif
