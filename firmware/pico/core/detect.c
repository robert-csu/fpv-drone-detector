#include "detect.h"

void detect_init(detect_t *detect){
    detect->state = DETECT_IDLE;
}

detect_state_t detect_step(detect_t *detect, const detect_window_t *window){
    (void) window;
    return detect->state;
}

const char *detect_state_name(detect_state_t state){
    switch(state){
        case DETECT_IDLE:
            return "IDLE";
        case DETECT_WATCH:
            return "WATCH";
        case DETECT_ALERT:
            return "ALERT";
        case DETECT_DEGRADED:
            return "DEGRADED";
        default:
            return "UNKNOWN";
    }
}