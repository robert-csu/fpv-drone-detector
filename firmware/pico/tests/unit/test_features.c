#include <string.h>

#include "../harness.h"
#include "../../core/features.h"
#include "../../core/config.h"

static uint16_t big[BLOCK_SAMPLES];

static void fill_big(uint16_t value){
    for (size_t i = 0; i < BLOCK_SAMPLES; i++) big[i] = value;
}

static void check_stats(const uint16_t *samples, size_t n_samples, uint16_t threshold, uint16_t mean, uint16_t max, uint32_t above){
    block_stats_t stats;
    memset(&stats, 0xA5, sizeof(stats));
    block_stats(samples, n_samples, threshold, &stats);
    CHECK_EQ_INT(stats.mean, mean);
    CHECK_EQ_INT(stats.max, max);
    CHECK_EQ_INT(stats.n_above, above);
}

static void test_constant_block(void){
    uint16_t s[10];
    for (size_t i = 0; i < 10; i++) s[i] = 100;
    check_stats(s, 10, 50, 100, 100, 10);
    check_stats(s, 10, 100, 100, 100, 0); // strictly above: equal doesn't count
    check_stats(s, 10, 99, 100, 100, 10);
}

static void test_ramp(void){
    uint16_t s[10];
    for (size_t i = 0; i < 10; i++) s[i] = (uint16_t)i;
    check_stats(s, 10, 4, 5, 9, 5); // mean 4.5 rounds up to 5
}

static void test_square_wave(void){
    uint16_t s[10];
    for (size_t i = 0; i < 10; i++) s[i] = (uint16_t)((i % 2) ? 4000 : 0);
    check_stats(s, 10, 2000, 2000, 4000, 5);
}

static void test_rounds_half_up(void){
    uint16_t s[2] = { 1, 2 };
    check_stats(s, 2, 0, 2, 2, 2); // 1.5 rounds up
}

static void test_single_sample(void){
    uint16_t s[1] = { 1234 };
    check_stats(s, 1, 1000, 1234, 1234, 1);
}

static void test_empty_block(void){
    check_stats(NULL, 0, 0, 0, 0, 0); // no crash, no divide by zero
}

static void test_full_block_zeros(void){
    fill_big(0);
    check_stats(big, BLOCK_SAMPLES, 0, 0, 0, 0);
}

static void test_full_block_max(void){
    fill_big(4095);
    check_stats(big, BLOCK_SAMPLES, 4094, 4095, 4095, BLOCK_SAMPLES);
}

static void test_clamps_out_of_range(void){
    uint16_t s[2] = { 0xFFFF, 0xFFFF };
    check_stats(s, 2, 4000, 4095, 4095, 2);
}

static void test_mixed_clamp(void){
    uint16_t s[2] = { 0, 0x8000 }; // second one has the error flag set
    check_stats(s, 2, 100, 2048, 4095, 1);
}

int main(void)
{
    test_constant_block();
    test_ramp();
    test_square_wave();
    test_rounds_half_up();
    test_single_sample();
    test_empty_block();
    test_full_block_zeros();
    test_full_block_max();
    test_clamps_out_of_range();
    test_mixed_clamp();
    return harness_exit();
}
