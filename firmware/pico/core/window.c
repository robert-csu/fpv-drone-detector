#include "window.h"
#include <string.h>

void window_split(const uint16_t *interleaved, size_t n_pairs, uint16_t *front, uint16_t *back){
    for(size_t i = 0; i < n_pairs; i++){
        front[i] = interleaved[2 * i];
        back[i] = interleaved[2 * i + 1];
    }
}

void window_builder_init(window_builder_t *builder){
    memset(builder, 0, sizeof(*builder));
}

void window_builder_drop(window_builder_t *builder){
    builder->dropped = 1;
}

static void side_add(window_side_t *side, uint32_t index, const uint16_t *samples, uint16_t threshold){
    block_stats(samples, BLOCK_SAMPLES, threshold, &side->stats[index]);
    side->means[index] = side->stats[index].mean;
    hist_add(&side->hist, samples, BLOCK_SAMPLES);
    if(index == 0){
        side->low = samples[0];
    }
    for(size_t i = 0; i < BLOCK_SAMPLES; i++){
        if(samples[i] < side->low){
            side->low = samples[i];
        }
        if(samples[i] > side->high){
            side->high = samples[i];
        }
    }
}

int window_builder_add(window_builder_t *builder, const uint16_t *front, const uint16_t *back, uint16_t front_threshold, uint16_t back_threshold, uint32_t t_ms, detect_window_t *out){
    side_add(&builder->front, builder->n_blocks, front, front_threshold);
    side_add(&builder->back, builder->n_blocks, back, back_threshold);
    builder->n_blocks++;
    if(builder->n_blocks < WINDOW_BLOCKS){
        return 0;
    }

    memset(out, 0, sizeof(*out));
    out->t_ms = t_ms;
    if(!builder->dropped){
        out->n_blocks = builder->n_blocks;
        out->front_mean = window_mean(builder->front.means, WINDOW_BLOCKS);
        out->back_mean = window_mean(builder->back.means, WINDOW_BLOCKS);
        out->front_gap_permille = window_gap_permille(builder->front.stats, WINDOW_BLOCKS, BLOCK_SAMPLES);
        out->back_gap_permille = window_gap_permille(builder->back.stats, WINDOW_BLOCKS, BLOCK_SAMPLES);
        out->front_quiet = hist_percentile(&builder->front.hist, QUIET_PERMILLE);
        out->back_quiet = hist_percentile(&builder->back.hist, QUIET_PERMILLE);
        out->front_flat = builder->front.high - builder->front.low <= HEALTH_FLAT_SPREAD;
        out->back_flat = builder->back.high - builder->back.low <= HEALTH_FLAT_SPREAD;
    }
    window_builder_init(builder);
    return 1;

}