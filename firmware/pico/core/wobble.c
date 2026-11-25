#include "wobble.h"

#include <string.h>

void wobble_init(wobble_t *wobble){
    memset(wobble, 0, sizeof(*wobble));
}

// mean of n levels starting at slot first, wrapping around the buffer
static int32_t mean_from(const wobble_t *wobble, uint32_t first, uint32_t n){
    int32_t sum = 0;
    for(uint32_t i = 0; i < n; i++){
        sum += wobble->lag[(first + i) % WOBBLE_LAG_WINDOWS];
    }
    return sum / (int32_t)n;
}

static void learn_value(wobble_t *wobble, int32_t level_dbm10){
    int32_t value = level_dbm10 * WOBBLE_SCALE;
    if(wobble->learned == 0){
        wobble->avg = value;
    }
    if(wobble->learned < WOBBLE_AVERAGE_WINDOWS){
        wobble->learned++;
    }
    int32_t error = value - wobble->avg;
    int32_t n = (int32_t)wobble->learned;
    wobble->avg += error / n;
    wobble->dev += ((error < 0 ? -error : error) - wobble->dev) / n;
}

void wobble_update(wobble_t *wobble, int32_t level_dbm10, int learn){
    // when the buffer is full, next is also the oldest level
    if(learn && wobble->count == WOBBLE_LAG_WINDOWS){
        learn_value(wobble, mean_from(wobble, wobble->next, WOBBLE_MEAN_WINDOWS));
    }
    wobble->lag[wobble->next] = (int16_t)level_dbm10;
    wobble->next = (wobble->next + 1) % WOBBLE_LAG_WINDOWS;
    if(wobble->count < WOBBLE_LAG_WINDOWS){
        wobble->count++;
    }
}

int32_t wobble_recent_dbm10(const wobble_t *wobble){
    uint32_t n = wobble->count < WOBBLE_MEAN_WINDOWS ? wobble->count : WOBBLE_MEAN_WINDOWS;
    if(n == 0){
        return 0;
    }
    return mean_from(wobble, (wobble->next + WOBBLE_LAG_WINDOWS - n) % WOBBLE_LAG_WINDOWS, n);
}

int wobble_ready(const wobble_t *wobble){
    return wobble->learned >= WOBBLE_READY_WINDOWS;
}

int32_t wobble_threshold_dbm10(const wobble_t *wobble){
    int32_t margin = WOBBLE_MULTIPLIER * wobble->dev / WOBBLE_SCALE;
    if(margin < WOBBLE_MIN_MARGIN_DBM10){
        margin = WOBBLE_MIN_MARGIN_DBM10;
    }
    if(margin > WOBBLE_MAX_MARGIN_DBM10){
        margin = WOBBLE_MAX_MARGIN_DBM10;
    }
    return wobble->avg / WOBBLE_SCALE + margin;
}
