#ifndef FEATURES_H
#define FEATURES_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t mean; // rounded to nearest integer
    uint16_t max;
    uint32_t n_above; // samples strictly greater than the threshold
} block_stats_t;

void block_stats(const uint16_t *samples, size_t n_samples, uint16_t threshold, block_stats_t *stats);

uint16_t window_mean(const uint16_t *block_means, size_t n_blocks);

uint16_t window_gap_permille(const block_stats_t *blocks, size_t n_blocks, size_t samples_per_block);

#endif // FEATURES_H