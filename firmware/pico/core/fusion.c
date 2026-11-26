#include "fusion.h"

#include <string.h>

#define NOTHING (-10000)

void fusion_init(fusion_t *fusion){
    memset(fusion, 0, sizeof(*fusion));
    for(int i = 0; i < FUSION_SLOTS; i++){
        fusion->second_max[i] = NOTHING;
    }
    fusion->before_turn = NOTHING;
}

static int32_t strongest_before(const fusion_t *fusion){
    uint32_t now = fusion->windows / 10;
    int32_t strongest = NOTHING;
    for(uint32_t age = 2; age < FUSION_SLOTS && age <= now; age++){
        int32_t level = fusion->second_max[(now - age) % FUSION_SLOTS];
        if(level > strongest){
            strongest = level;
        }
    }
    return strongest;
}

alert_tier_t fusion_step(fusion_t *fusion, alert_tier_t tier, int32_t level_dbm10, int32_t slope_mdb, int walking, int turned){
    uint32_t slot = (fusion->windows / 10) % FUSION_SLOTS;
    if(fusion->windows % 10 == 0){
        fusion->second_max[slot] = NOTHING;
    }
    if(level_dbm10 > fusion->second_max[slot]){
        fusion->second_max[slot] = level_dbm10;
    }

    if(turned){
        if(!fusion->was_turned && fusion->turn_hold == 0){
            fusion->before_turn = strongest_before(fusion);
        }
        fusion->turn_hold = FUSION_TURN_HOLD_WINDOWS;
    }
    else if(fusion->turn_hold > 0){
        fusion->turn_hold--;
    }
    fusion->was_turned = turned;
    fusion->windows++;

    if(tier == TIER_NONE){
        fusion->blame_turn = 0;
        fusion->blame_walk = 0;
        fusion->last = tier;
        return tier;
    }
    if(fusion->last == TIER_NONE){
        fusion->blame_turn = fusion->turn_hold > 0;
        fusion->blame_walk = walking;
    }
    fusion->last = tier;

    if(level_dbm10 > fusion->before_turn + FUSION_TURN_MARGIN_DBM10){
        fusion->blame_turn = 0;
    }
    if(slope_mdb >= FUSION_WALK_FAST_MDB_PER_S){
        fusion->blame_walk = 0;
    }

    int explained = (fusion->blame_turn && fusion->turn_hold > 0) || (fusion->blame_walk && walking);
    return explained ? TIER_1 : tier;
}