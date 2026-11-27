#include "detect.h"
#include "health.h"
#include "window.h"
#include <assert.h>

static window_builder_t b;
static uint16_t raw[2 * BLOCK_SAMPLES], front[BLOCK_SAMPLES], back[BLOCK_SAMPLES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size){
    if(size < 4) return 0;
    detect_t d; health_t h; detect_init(&d); health_init(&h); window_builder_init(&b);
    for(int block = 0; block < 25; block++){
        for(size_t i = 0; i < 2 * BLOCK_SAMPLES; i++){
            size_t k = (i + (size_t)block * 7) % (size - 1);
            raw[i] = (uint16_t)(data[k] | (data[k + 1] << 8));
        }
        window_split(raw, BLOCK_SAMPLES, front, back);
        if((data[block % size] & 31) == 0) window_builder_drop(&b);
        detect_window_t w;
        if(window_builder_add(&b, front, back, detect_duty_threshold(&d.front), detect_duty_threshold(&d.back), 0, &w)){
            assert(w.front_gap_permille <= 1000 && w.back_gap_permille <= 1000);
            assert(w.front_mean <= ADC_MAX_COUNTS && w.front_quiet <= ADC_MAX_COUNTS);
            health_apply(&h, &w);
            detect_step(&d, &w);
        }
    }
    return 0;
}
