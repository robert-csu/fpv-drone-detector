#include "detect.h"
#include "calib.h"
#include "config.h"
#include "trend.h"

#include <string.h>

static void sector_init(sector_t *sector){
    baseline_init(&sector->baseline);
    wobble_init(&sector->wobble);
    memset(sector->history, 0, sizeof(sector->history));
    sector->history_n = 0;
    sector->level = INT16_MIN;
    sector->slope = 0;
}

static int sector_qualifies(sector_t *sector, uint16_t mean, uint16_t gap, int learn){
    int32_t level = adc_to_dbm10(mean);

    if(learn || !baseline_ready(&sector->baseline)){
        baseline_update(&sector->baseline, level);
    }
    wobble_update(&sector->wobble, level, learn);

    if(sector->history_n == SLOPE_WINDOWS){
        memmove(sector->history, sector->history + 1, (SLOPE_WINDOWS - 1) * sizeof(sector->history[0]));
        sector->history[SLOPE_WINDOWS - 1] = (int16_t)level;
    }
    else{
        sector->history[sector->history_n++] = (int16_t)level;
    }

    int rising = 0;
    sector->level = level;
    sector->slope = 0;
    if(sector->history_n == SLOPE_WINDOWS){
        int32_t slope = 0;
        if(ls_slope_mdb_per_s(sector->history, SLOPE_WINDOWS, &slope)){
            sector->slope = slope;
            rising = slope >= SLOPE_MIN_MDB_PER_S;
        }
    }

    int32_t min_detect = baseline_ready(&sector->baseline) ? baseline_dbm10(&sector->baseline) + MIN_DETECT_MARGIN_DBM10 : MIN_DETECT_DBM10;
    int high = level >= min_detect;
    if(wobble_ready(&sector->wobble)){
        min_detect = wobble_threshold_dbm10(&sector->wobble);
        high = wobble_recent_dbm10(&sector->wobble) >= min_detect && level >= min_detect - WOBBLE_NOW_BELOW_DBM10;
    }

    int strong = gap <= GAP_MAX_PERMILLE && level >= ALERT_LEVEL_DBM10;
    int approaching = gap <= GAP_MAX_RISING_PERMILLE && high && rising;
    return strong || approaching;
}

uint16_t detect_duty_threshold(const sector_t *sector){
    if(!baseline_ready(&sector->baseline)){
        return DUTY_THRESHOLD_COUNTS;
    }
    int32_t level = baseline_dbm10(&sector->baseline) + DUTY_MARGIN_DBM10;
    if(level > DUTY_THRESHOLD_MAX_DBM10){
        level = DUTY_THRESHOLD_MAX_DBM10;
    }
    return dbm10_to_adc(level);
}

void detect_init(detect_t *detect){
    detect->state = DETECT_IDLE;
    detect->qualifying = 0;
    sector_init(&detect->front);
    sector_init(&detect->back);
    sector_init(&detect->front_quiet);
    sector_init(&detect->back_quiet);
    detect->level = INT16_MIN;
    detect->slope = 0;
    detect->confirm = CONFIRM_WINDOWS;
}

void detect_set_imu_lost(detect_t *detect, int lost){
    detect->confirm = lost ? CONFIRM_WINDOWS_NO_IMU : CONFIRM_WINDOWS;
    if(detect->qualifying > detect->confirm){
        detect->qualifying = detect->confirm;
    }
}

static void note_channel(detect_t *detect, const sector_t *sector, int qualified){
    if(sector->level > detect->level){
        detect->level = sector->level;
    }
    if(qualified && sector->slope > detect->slope){
        detect->slope = sector->slope;
    }
}

detect_state_t detect_step(detect_t *detect, const detect_window_t *window){
    int qualifies = 0;
    detect->slope = 0;

    if(window->n_blocks == 0){
        detect->front.history_n = 0;
        detect->back.history_n = 0;
        detect->front_quiet.history_n = 0;
        detect->back_quiet.history_n = 0;
    }
    else{
        int learn = detect->state == DETECT_IDLE;
        int front = 0;
        int back = 0;
        int front_quiet = 0;
        int back_quiet = 0;
        if(window->front_fault){
            sector_init(&detect->front);
            sector_init(&detect->front_quiet);
        }
        else{
            front = sector_qualifies(&detect->front, window->front_mean, window->front_gap_permille, learn);
            if(window->front_quiet != 0){
                front_quiet = sector_qualifies(&detect->front_quiet, window->front_quiet, 0, learn);
            }
        }
        if(window->back_fault){
            sector_init(&detect->back);
            sector_init(&detect->back_quiet);
        }
        else{
            back = sector_qualifies(&detect->back, window->back_mean, window->back_gap_permille, learn);
            if(window->back_quiet != 0){
                back_quiet = sector_qualifies(&detect->back_quiet, window->back_quiet, 0, learn);
            }
        }
        qualifies = front || back || front_quiet || back_quiet;

        detect->level = INT16_MIN;
        note_channel(detect, &detect->front, front);
        note_channel(detect, &detect->back, back);
        if(window->front_quiet != 0){
            note_channel(detect, &detect->front_quiet, front_quiet);
        }
        if(window->back_quiet != 0){
            note_channel(detect, &detect->back_quiet, back_quiet);
        }
    }

    if(qualifies){
        if(detect->qualifying < detect->confirm){
            detect->qualifying++;
        }
    }
    else if(detect->qualifying > MISS_PENALTY){
        detect->qualifying -= MISS_PENALTY;
    }
    else {
        detect->qualifying = 0;
    }

    if(window->front_fault && window->back_fault){
        detect->qualifying = 0;
        detect->state = DETECT_DEGRADED;
    }
    else if(detect->qualifying == 0){
        detect->state = DETECT_IDLE;
    }
    else if(detect->qualifying < detect->confirm){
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