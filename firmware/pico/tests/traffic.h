#ifndef TRAFFIC_H
#define TRAFFIC_H

#include "rng.h"
#include "power.h"
#include "../core/detect.h"
#include "../core/features.h"
#include "../core/config.h"

#include <stdint.h>

#define FLOOR_COUNTS 856 // 0.69 V idle, -52.4 dBm

typedef struct {
    int on; // inside a burst
    uint32_t left; // samples left in the current segment
    uint32_t last_on; // length of the last burst
} traffic_t;

static inline uint16_t dbm10_to_counts(int dbm10){ // inverse of adc_to_dbm10, only needed by tests
    return (uint16_t)(((long)(dbm10 + 747) * 100000 + 13040) / 26079);
}

static inline uint32_t off_length(uint32_t on_length, unsigned duty_permille){
    uint32_t mean_gap = (uint32_t)((uint64_t)on_length * (1000 - duty_permille) / duty_permille);
    return mean_gap / 2 + rng() % (mean_gap + 1);
}

static inline void fill_block(uint16_t *buf, traffic_t *traffic, unsigned duty_permille, uint32_t fixed_on, uint16_t on_counts, uint16_t base_counts){
    for(size_t i = 0; i < BLOCK_SAMPLES; i++){
        while(traffic->left == 0){
            traffic->on = !traffic->on;
            if(traffic->on){
                traffic->left = fixed_on ? fixed_on : 50 + rng() % 1201;
                traffic->last_on = traffic->left;
            }
            else{
                traffic->left = off_length(traffic->last_on, duty_permille);
            }
        }
        traffic->left--;
        buf[i] = (uint16_t)((traffic->on ? add_counts(base_counts, on_counts) : base_counts) + (int)(rng() % 5) - 2);
    }
}

// one 100 ms window of traffic on the front sector, the back sector idle
static inline detect_window_t traffic_window(traffic_t *traffic, unsigned duty_permille, uint32_t fixed_on, uint16_t on_counts, uint16_t base_counts, uint16_t threshold, uint32_t t_ms){
    static uint16_t buf[BLOCK_SAMPLES];
    static level_hist_t hist;
    block_stats_t stats[WINDOW_BLOCKS];
    uint16_t means[WINDOW_BLOCKS];

    hist_clear(&hist);
    for(size_t b = 0; b < WINDOW_BLOCKS; b++){
        fill_block(buf, traffic, duty_permille, fixed_on, on_counts, base_counts);
        block_stats(buf, BLOCK_SAMPLES, threshold, &stats[b]);
        means[b] = stats[b].mean;
        hist_add(&hist, buf, BLOCK_SAMPLES);
    }
    detect_window_t window = { .t_ms = t_ms, .n_blocks = WINDOW_BLOCKS, .front_mean = window_mean(means, WINDOW_BLOCKS), .back_mean = FLOOR_COUNTS, .front_gap_permille = window_gap_permille(stats, WINDOW_BLOCKS, BLOCK_SAMPLES), .back_gap_permille = 1000, .front_quiet = hist_percentile(&hist, QUIET_PERMILLE) };
    return window;
}

#endif