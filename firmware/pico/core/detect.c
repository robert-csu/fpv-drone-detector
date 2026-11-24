#include "detect.h"
#include "calib.h"
#include "config.h"

void detect_init(detect_t *detect){
    detect->state = DETECT_IDLE;
    detect->qualifying = 0;
}

detect_state_t detect_step(detect_t *detect, const detect_window_t *window){
    uint16_t loud = window->front_mean > window->back_mean ? window->front_mean : window->back_mean;
    int qualifies = window->n_blocks > 0 && adc_to_dbm10(loud) >= ALERT_LEVEL_DBM10;
    if(qualifies){
        if(detect->qualifying < CONFIRM_WINDOWS){
            detect->qualifying++;
        }
    }
    else {
        detect->qualifying = 0;
    }

    if(detect->qualifying == 0){
        detect->state = DETECT_IDLE;
    }
    else if(detect->qualifying < CONFIRM_WINDOWS){
        detect->state = DETECT_WATCH;
    }
    else {
        detect->state = DETECT_ALERT;
    }
    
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