#include "pattern.h"

outputs_t pattern_alert(alert_tier_t tier, uint32_t t_ms){
    outputs_t out = { 0, 0 };
    switch(tier){
        case TIER_1:
            out.motor = t_ms % 1000 < 200;
            break;
        case TIER_2:
            out.motor = 1;
            out.beeper = t_ms % 1000 < 100;
            break;
        case TIER_3:
            out.motor = 1;
            out.beeper = t_ms % 250 < 100;
            break;
        case TIER_NONE:
        default:
            break;
    }
    return out;
}

int pattern_fault_beep(uint32_t since_ms){
    uint32_t t = since_ms % FAULT_REPEAT_MS;
    return t < 600 && t % 200 < 80;
}
