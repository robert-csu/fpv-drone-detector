#ifndef WINDOW_H
#define WINDOW_H

#include "config.h"
#include "detect.h"
#include "features.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    block_stats_t stats[WINDOW_BLOCKS];
    uint16_t means[WINDOW_BLOCKS];
    level_hist_t hist;
    uint16_t low, high; // smallest and largest sample in the window
} window_side_t;

typedef struct {
    window_side_t front;
    window_side_t back;
    uint32_t n_blocks; // blocks taken so far
    int dropped; // data was lost, so this window is not usable
} window_builder_t;

void window_split(const uint16_t *interleaved, size_t n_pairs, uint16_t *front, uint16_t *back);

void window_builder_init(window_builder_t *builder);

int window_builder_add(window_builder_t *builder, const uint16_t *front, const uint16_t *back, uint16_t front_threshold, uint16_t back_threshold, uint32_t t_ms, detect_window_t *out);

void window_builder_drop(window_builder_t *builder);

#endif
