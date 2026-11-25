#ifndef FEATURES_H
#define FEATURES_H

#include "config.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t mean; // rounded to nearest integer
    uint16_t max;
    uint32_t n_above; // samples strictly greater than the threshold
} block_stats_t;

typedef struct {
    uint16_t bins[HIST_BINS]; // one window is 25000 samples, so a bin cannot overflow
    uint32_t total;
} level_hist_t;

void block_stats(const uint16_t *samples, size_t n_samples, uint16_t threshold, block_stats_t *stats);

uint16_t window_mean(const uint16_t *block_means, size_t n_blocks);

uint16_t window_gap_permille(const block_stats_t *blocks, size_t n_blocks, size_t samples_per_block);

void hist_clear(level_hist_t *hist);

void hist_add(level_hist_t *hist, const uint16_t *samples, size_t n_samples);

uint16_t hist_percentile(const level_hist_t *hist, uint16_t permille);

#endif // FEATURES_H