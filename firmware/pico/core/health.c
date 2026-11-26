#include "health.h"

const char *health_reason_name(health_reason_t reason){
    switch(reason){
        case HEALTH_OK:
            return "ok";
        case HEALTH_LOW:
            return "low";
        case HEALTH_RAILED:
            return "railed";
        case HEALTH_FLAT:
            return "flat";
        default:
            return "unknown";
    }
}

health_reason_t health_classify(uint16_t mean, int flat){
    if(mean < HEALTH_LOW_COUNTS){
        return HEALTH_LOW;
    }
    if(mean >= HEALTH_RAIL_COUNTS){
        return HEALTH_RAILED;
    }
    return flat ? HEALTH_FLAT : HEALTH_OK;
}

void health_sector_init(sector_health_t *health){
    health->reason = HEALTH_OK;
    health->run = 0;
}

int health_sector_update(sector_health_t *health, uint16_t mean, int flat){
    health_reason_t seen = health_classify(mean, flat);
    int degraded = health->reason != HEALTH_OK;

    if((seen != HEALTH_OK) == degraded){
        health->run = 0;
        return 0;
    }
    health->run++;
    if(health->run < (degraded ? HEALTH_RECOVER_WINDOWS : HEALTH_FAIL_WINDOWS)){
        return 0;
    }
    health->reason = seen;
    health->run = 0;
    return 1;
}

void health_init(health_t *health){
    health_sector_init(&health->front);
    health_sector_init(&health->back);
}

int health_apply(health_t *health, detect_window_t *window){
    int changed = 0;
    if(window->n_blocks != 0){
        if(health_sector_update(&health->front, window->front_mean, window->front_flat)){
            changed |= HEALTH_FRONT_CHANGED;
        }
        if(health_sector_update(&health->back, window->back_mean, window->back_flat)){
            changed |= HEALTH_BACK_CHANGED;
        }
    }
    window->front_fault = health->front.reason != HEALTH_OK;
    window->back_fault = health->back.reason != HEALTH_OK;
    return changed;
}