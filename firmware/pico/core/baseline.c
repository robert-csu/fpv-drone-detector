#include "baseline.h"

void baseline_init(baseline_t *baseline){
    baseline->level_mdb = 0;
    baseline->warmup_sum = 0;
    baseline->warmup_n = 0;
}

void baseline_update(baseline_t *baseline, int32_t level_dbm10){
    if(baseline->warmup_n < BASELINE_WARMUP_WINDOWS){
        baseline->warmup_sum += level_dbm10;
        baseline->warmup_n++;
        baseline->level_mdb = baseline->warmup_sum * 100 / (int32_t)baseline->warmup_n;
        return;
    }

    int32_t diff = level_dbm10 * 100 - baseline->level_mdb;
    if(diff > BASELINE_UP_MDB_PER_WINDOW){
        diff = BASELINE_UP_MDB_PER_WINDOW;
    }
    else if(diff < -BASELINE_DOWN_MDB_PER_WINDOW){
        diff = -BASELINE_DOWN_MDB_PER_WINDOW;
    }
    baseline->level_mdb += diff;
}

int baseline_ready(const baseline_t *baseline){
    return baseline->warmup_n >= BASELINE_WARMUP_WINDOWS;
}

int32_t baseline_dbm10(const baseline_t *baseline){
    int32_t v = baseline->level_mdb;
    return (v >= 0 ? v + 50 : v - 50) / 100;
}