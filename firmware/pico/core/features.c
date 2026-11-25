#include "features.h"
#include "config.h"

#include <string.h>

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

uint16_t window_gap_permille(const block_stats_t *blocks, size_t n_blocks, size_t samples_per_block){
    if(blocks == NULL || n_blocks == 0 || samples_per_block == 0) {
        return 0;
    }

    uint64_t total = (uint64_t)n_blocks * samples_per_block;
    uint64_t gaps = 0;

    for(size_t i = 0; i < n_blocks; i++) {
        uint64_t above = blocks[i].n_above;
        if(above > samples_per_block) {
            above = samples_per_block;
        }
        gaps += samples_per_block - above;
    }

    return (uint16_t)((gaps * 1000 + total / 2) / total);
}

void hist_clear(level_hist_t *hist){
    memset(hist, 0, sizeof(*hist));
}

void hist_add(level_hist_t *hist, const uint16_t *samples, size_t n_samples){
    for(size_t i = 0; i < n_samples; i++){
        uint32_t v = samples[i];
        if(v > ADC_MAX_COUNTS){
            v = ADC_MAX_COUNTS;
        }
        if(hist->bins[v >> HIST_SHIFT] < UINT16_MAX){
            hist->bins[v >> HIST_SHIFT]++;
            hist->total++;
        }
    }

}

uint16_t hist_percentile(const level_hist_t *hist, uint16_t permille){
    if(hist->total == 0){
        return 0;
    }
    uint64_t need = ((uint64_t)hist->total * permille + 999) / 1000; // round up
    if(need == 0){
        need = 1;
    }
    uint64_t count = 0;
    for(uint32_t bin = 0; bin < HIST_BINS; bin++){
        count += hist->bins[bin];
        if(count >= need){
            return (uint16_t)(bin << HIST_SHIFT);
        }
    }
    return (uint16_t)((HIST_BINS - 1) << HIST_SHIFT);
}
