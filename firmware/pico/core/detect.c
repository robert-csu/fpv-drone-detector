#include "detect.h"
#include "calib.h"
#include "config.h"
#include "trend.h"

#include <string.h>

void detect_init(detect_t *detect){
    detect->state = DETECT_IDLE;
    detect->qualifying = 0;
    memset(detect->history, 0, sizeof(detect->history));
    detect->history_n = 0;
}

detect_state_t detect_step(detect_t *detect, const detect_window_t *window){
    int qualifies = 0;

    if(window->n_blocks == 0){
        detect->history_n = 0;
    }
    else{
        int front_louder = window->front_mean > window->back_mean;
        uint16_t loud = front_louder ? window->front_mean : window->back_mean;
        uint16_t gap = front_louder ? window->front_gap_permille : window->back_gap_permille;

        if(window->front_mean == window->back_mean && window->front_gap_permille < window->back_gap_permille){
            gap = window->front_gap_permille; // a tie: use the more continuous sector, so front/back order does not matter
        }

        int32_t level = adc_to_dbm10(loud);

        if(detect->history_n == SLOPE_WINDOWS){
            memmove(detect->history, detect->history + 1, (SLOPE_WINDOWS - 1) * sizeof(detect->history[0]));
            detect->history[SLOPE_WINDOWS - 1] = (int16_t)level;
        }
        else{
            detect->history[detect->history_n++] = (int16_t)level;
        }

        int rising = 0;
        if(detect->history_n == SLOPE_WINDOWS){
            int32_t slope = 0;
            rising = ls_slope_mdb_per_s(detect->history, SLOPE_WINDOWS, &slope) && slope >= SLOPE_MIN_MDB_PER_S;
        }

        int continuous = gap <= GAP_MAX_PERMILLE;
        qualifies = continuous && (level >= ALERT_LEVEL_DBM10 || (level >= MIN_DETECT_DBM10 && rising));
    }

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