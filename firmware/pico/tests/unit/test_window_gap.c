#include "../harness.h"
#include "../../core/features.h"
#include "../../core/config.h"

static void check_uniform(size_t n_blocks, size_t samples, uint32_t n_above, uint16_t expected){
    block_stats_t b[WINDOW_BLOCKS * 4];
    for (size_t i = 0; i < n_blocks; i++){
        b[i] = (block_stats_t){ .mean = 0, .max = 0, .n_above = n_above };
    }
    CHECK_EQ_INT(window_gap_permille(b, n_blocks, samples), expected);
}

static void test_all_above_is_continuous(void){
    check_uniform(WINDOW_BLOCKS, BLOCK_SAMPLES, BLOCK_SAMPLES, 0);
}

static void test_none_above_is_all_gap(void){
    check_uniform(WINDOW_BLOCKS, BLOCK_SAMPLES, 0, 1000);
}

static void test_half_above(void){
    check_uniform(WINDOW_BLOCKS, BLOCK_SAMPLES, 1250, 500);
}

static void test_five_percent_gap(void){check_uniform(WINDOW_BLOCKS, BLOCK_SAMPLES, 2375, 50);
}

static void test_single_block(void){
    check_uniform(1, BLOCK_SAMPLES, 2500 - 25, 10);
}

static void test_one_sample_blocks(void){
    check_uniform(1, 1, 0, 1000);
    check_uniform(1, 1, 1, 0);
}

static void test_mixed_blocks(void){
    block_stats_t b[2] = { { .n_above = 2500 }, { .n_above = 0 } };
    CHECK_EQ_INT(window_gap_permille(b, 2, BLOCK_SAMPLES), 500);
}

static void test_rounding(void){
    check_uniform(1, 3, 2, 333);
    check_uniform(1, 3, 1, 667);
    check_uniform(1, 16, 15, 63);
}

static void test_no_gap_information(void){
    CHECK_EQ_INT(window_gap_permille(NULL, 0, BLOCK_SAMPLES), 0);
    block_stats_t b[1] = { { .n_above = 0 } };
    CHECK_EQ_INT(window_gap_permille(b, 0, BLOCK_SAMPLES), 0);
    CHECK_EQ_INT(window_gap_permille(b, 1, 0), 0);
}

static void test_corrupt_count_is_clamped(void){
    check_uniform(WINDOW_BLOCKS, BLOCK_SAMPLES, 3000, 0);
}

static void test_resolution_is_one_permille(void){
    block_stats_t b[WINDOW_BLOCKS];
    for (size_t i = 0; i < WINDOW_BLOCKS; i++) b[i] = (block_stats_t){ .n_above = 2375 };
    b[0].n_above = 2374;
    CHECK_EQ_INT(window_gap_permille(b, WINDOW_BLOCKS, BLOCK_SAMPLES), 50);
}

int main(void)
{
    test_all_above_is_continuous();
    test_none_above_is_all_gap();
    test_half_above();
    test_five_percent_gap();
    test_single_block();
    test_one_sample_blocks();
    test_mixed_blocks();
    test_rounding();
    test_no_gap_information();
    test_corrupt_count_is_clamped();
    test_resolution_is_one_permille();
    return harness_exit();
}

