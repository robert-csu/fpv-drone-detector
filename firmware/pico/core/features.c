#include "features.h"
#include "config.h"

void block_stats(const uint16_t *samples, size_t n_samples, uint16_t threshold, block_stats_t *stats) {
    if(n_samples == 0) {
        stats->mean = 0;
        stats->max = 0;
        stats->n_above = 0;
        return;
    }

    uint32_t sum = 0;
    uint32_t max = 0;
    uint32_t above = 0;

    for(size_t i = 0; i < n_samples; i++) {
        uint32_t v = samples[i];
        if(v > ADC_MAX_COUNTS){
            v = ADC_MAX_COUNTS;
        }
        sum += v;
        if(v > max){
            max = v;
        }
        if(v > threshold){
            above++;
        }
    }
    stats->mean = (uint16_t)((sum + n_samples / 2) / n_samples); // round half up
    stats->max = (uint16_t)max;
    stats->n_above = above;
}

uint16_t window_mean(const uint16_t *block_means, size_t n_blocks) {
    if(n_blocks == 0) {
        return 0;
    }

    uint32_t sum = 0;
    for(size_t i = 0; i < n_blocks; i++) {
        sum += block_means[i];
    }
    return (uint16_t)((sum + n_blocks / 2) / n_blocks); // round half up
}