#include "../harness.h"
#include "../rng.h"
#include "../../core/features.h"
#include "../../core/config.h"

static level_hist_t hist;

static void fill(uint16_t value, size_t n){
    for(size_t i = 0; i < n; i++){
        hist_add(&hist, &value, 1);
    }
}

static void test_empty_is_zero(void){
    hist_clear(&hist);
    CHECK_EQ_INT(hist_percentile(&hist, QUIET_PERMILLE), 0);
}

static void test_constant(void){
    hist_clear(&hist);
    fill(1000, 100);
    CHECK_EQ_INT(hist_percentile(&hist, QUIET_PERMILLE), 1000);
}

static void test_rounds_down_to_the_bin(void){
    hist_clear(&hist);
    fill(1003, 100);
    CHECK_EQ_INT(hist_percentile(&hist, QUIET_PERMILLE), 1000);
}

static void check_two_levels(size_t n_low, uint16_t expected){
    hist_clear(&hist);
    fill(856, n_low);
    fill(2000, 100 - n_low);
    CHECK_EQ_INT(hist_percentile(&hist, QUIET_PERMILLE), expected);
}

static void test_two_levels(void){
    check_two_levels(4, 2000);
    check_two_levels(5, 856);
    check_two_levels(6, 856);
}

static void test_full_scale_and_over(void){
    hist_clear(&hist);
    fill(ADC_MAX_COUNTS, 10);
    fill(60000, 10);
    CHECK_EQ_INT(hist_percentile(&hist, 1000), 4092);
}

static void test_clear_forgets(void){
    hist_clear(&hist);
    fill(3000, 100);
    hist_clear(&hist);
    fill(900, 100);
    CHECK_EQ_INT(hist_percentile(&hist, 1000), 900);
}

static void test_at_least_95_percent_are_at_or_above(void){
    static uint16_t samples[BLOCK_SAMPLES];
    for(int round = 0; round < 50; round++){
        for(size_t i = 0; i < BLOCK_SAMPLES; i++){
            samples[i] = (uint16_t)(rng() % (ADC_MAX_COUNTS + 1));
        }
        hist_clear(&hist);
        hist_add(&hist, samples, BLOCK_SAMPLES);
        uint16_t quiet = hist_percentile(&hist, QUIET_PERMILLE);
        size_t at_or_above = 0;
        for(size_t i = 0; i < BLOCK_SAMPLES; i++){
            if(samples[i] >= quiet){
                at_or_above++;
            }
        }
        CHECK(at_or_above * 1000 >= BLOCK_SAMPLES * (1000 - QUIET_PERMILLE));
    }
}

int main(void){
    test_empty_is_zero();
    test_constant();
    test_rounds_down_to_the_bin();
    test_two_levels();
    test_full_scale_and_over();
    test_clear_forgets();
    test_at_least_95_percent_are_at_or_above();
    return harness_exit();
}
