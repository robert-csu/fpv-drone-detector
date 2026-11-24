#include "../harness.h"
#include "../rng.h"
#include "../../core/features.h"
#include "../../core/config.h"

static uint16_t buf[BLOCK_SAMPLES];

int main(void){
    for (uint32_t iter = 0; iter < 100000; iter++) {
        size_t n = 1 + (size_t)(rng() % BLOCK_SAMPLES);
        uint16_t threshold = (uint16_t)(rng() % 4200);
        block_stats_t stats;

        for(size_t i = 0; i < n; i++){
            buf[i] = (uint16_t)((rng() % 8 == 0) ? rng() : rng() % 4096);
        }
        block_stats(buf, n, threshold, &stats);

        uint64_t sum = 0;
        uint32_t max = 0, above = 0;
        for(size_t i = 0; i < n; i++){
            uint32_t v = buf[i] > ADC_MAX_COUNTS ? ADC_MAX_COUNTS : buf[i];
            sum += v;
            if (v > max) max = v;
            if (v > threshold) above++;
        }
        uint64_t mean = (sum + n / 2) / n;

        CHECK_EQ_INT(stats.mean, mean);
        CHECK_EQ_INT(stats.max, max);
        CHECK_EQ_INT(stats.n_above, above);

        CHECK(stats.max <= ADC_MAX_COUNTS);
        CHECK(stats.mean <= stats.max);
        CHECK(stats.n_above <= n);
        if(stats.max <= threshold){
            CHECK_EQ_INT(stats.n_above, 0);
        }
    }
}