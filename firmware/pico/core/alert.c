#include "alert.h"

#include <string.h>

void alert_init(alert_t *alert){
    memset(alert, 0, sizeof(*alert));
}

static alert_tier_t wanted_tier(alert_t *alert, int alerting, int32_t slope_mdb, int32_t level){
    if(alerting && slope_mdb >= SLOPE_MIN_MDB_PER_S && !alert->silenced){
        if(!alert->rose || level > alert->peak){
            alert->peak = level;
        }
        alert->rose = 1;
        return slope_mdb >= TIER_FAST_MDB_PER_S ? TIER_3 : TIER_2;
    }
    if(alert->rose){
        if(level > alert->peak){
            alert->peak = level;
        }
        return level >= alert->peak - TIER_HOLD_BELOW_DBM10 ? TIER_1 : TIER_NONE;
    }
    return alerting ? TIER_1 : TIER_NONE;
}

static void watch_silenced(alert_t *alert, int32_t level){
    if(level >= alert->silenced_level + TIER_RISE_AGAIN_DBM10){
        alert->silenced = 0;
        alert->steady = 0;
        return;
    }
    if(level < alert->silenced_level - TIER_HOLD_BELOW_DBM10){
        if(++alert->gone >= TIER_DOWN_WINDOWS){
            alert->silenced = 0;
            alert->steady = 0;
        }
    }
    else{
        alert->gone = 0;
    }
}

alert_tier_t alert_step(alert_t *alert, int alerting, int32_t slope_mdb, int32_t level_dbm10){
    if(alert->silenced){
        watch_silenced(alert, level_dbm10);
        if(alert->silenced){
            return alert->tier = TIER_NONE;
        }
    }

    alert_tier_t wanted = wanted_tier(alert, alerting, slope_mdb, level_dbm10);

    if(wanted >= alert->tier){
        alert->tier = wanted;
        alert->lower = 0;
    }
    else if(++alert->lower >= TIER_DOWN_WINDOWS){
        alert->tier = wanted;
        alert->lower = 0;
    }

    if(alert->tier == TIER_NONE){
        alert->rose = 0;
        alert->steady = 0;
    }
    else if(alert->tier == TIER_1){
        uint32_t limit = alert->rose ? TIER_HELD_WINDOWS : TIER_SHORT_WINDOWS;
        if(++alert->steady >= limit){
            alert->silenced = 1;
            alert->silenced_level = level_dbm10;
            alert->gone = 0;
            alert->rose = 0;
            alert->steady = 0;
            alert->tier = TIER_NONE;
        }
    }
    else{
        alert->steady = 0;
    }
    return alert->tier;
}
