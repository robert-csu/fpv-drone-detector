#include "../harness.h"
#include "../../core/baseline.h"

#include <string.h>

#define FLOOR (-524) // nominal idle floor, deci-dBm
#define LOUD (-300)

static void feed(baseline_t *baseline, int32_t level, uint32_t n_windows){
    for(uint32_t i = 0; i < n_windows; i++){
        baseline_update(baseline, level);
    }
}

static void test_not_ready_until_warmup_is_complete(void){
    baseline_t baseline;
    memset(&baseline, 0xA5, sizeof(baseline));
    baseline_init(&baseline);
    CHECK_EQ_INT(baseline_ready(&baseline), 0);
    feed(&baseline, FLOOR, BASELINE_WARMUP_WINDOWS - 1);
    CHECK_EQ_INT(baseline_ready(&baseline), 0);
    feed(&baseline, FLOOR, 1);
    CHECK_EQ_INT(baseline_ready(&baseline), 1);
}

static void test_constant_floor_stays_put(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, FLOOR, BASELINE_WARMUP_WINDOWS);
    CHECK_EQ_INT(baseline_dbm10(&baseline), FLOOR);
    feed(&baseline, FLOOR, 10000);
    CHECK_EQ_INT(baseline_dbm10(&baseline), FLOOR);
}

static void test_warmup_takes_the_mean(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, -520, BASELINE_WARMUP_WINDOWS / 2);
    feed(&baseline, -530, BASELINE_WARMUP_WINDOWS / 2);
    CHECK_EQ_INT(baseline_dbm10(&baseline), -525);
}

static void test_rises_slowly(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, FLOOR, BASELINE_WARMUP_WINDOWS);
    feed(&baseline, LOUD, 600); // 60 s of a loud signal: 600 * 2 mdB = 1.2 dB
    CHECK_EQ_INT(baseline_dbm10(&baseline), -512);
}

static void test_ignores_a_short_excursion(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, FLOOR, BASELINE_WARMUP_WINDOWS);
    feed(&baseline, LOUD, 30); // 3 s
    CHECK_NEAR(baseline_dbm10(&baseline), FLOOR, 1);
}

static void test_falls_fast_without_overshoot(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, -400, BASELINE_WARMUP_WINDOWS);
    feed(&baseline, FLOOR, 10);
    CHECK_EQ_INT(baseline_dbm10(&baseline), -410); // 1 deci-dB per window
    feed(&baseline, FLOOR, 114);
    CHECK_EQ_INT(baseline_dbm10(&baseline), FLOOR);
    feed(&baseline, FLOOR, 100);
    CHECK_EQ_INT(baseline_dbm10(&baseline), FLOOR); // stops there
}

static void test_does_not_follow_a_dive(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, FLOOR, BASELINE_WARMUP_WINDOWS);
    for(int32_t i = 0; i < 300; i++){ // 30 s rising from the floor to -30 dBm
        baseline_update(&baseline, FLOOR + (LOUD - FLOOR) * i / 299);
    }
    CHECK_NEAR(baseline_dbm10(&baseline), -518, 1);
    CHECK(LOUD - baseline_dbm10(&baseline) > 200); // the dive still stands out by over 20 dB
}

static void test_follows_slow_drift(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, FLOOR, BASELINE_WARMUP_WINDOWS);
    for(int32_t i = 0; i < 18000; i++){ // +5 dB over 30 minutes
        baseline_update(&baseline, FLOOR + 50 * i / 17999);
    }
    CHECK_NEAR(baseline_dbm10(&baseline), FLOOR + 50, 1);
    for(int32_t i = 0; i < 18000; i++){ // and back down
        baseline_update(&baseline, FLOOR + 50 - 50 * i / 17999);
    }
    CHECK_NEAR(baseline_dbm10(&baseline), FLOOR, 1);
}

static void test_a_signal_present_at_power_on_becomes_the_baseline(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, LOUD, BASELINE_WARMUP_WINDOWS);
    CHECK_EQ_INT(baseline_dbm10(&baseline), LOUD);
}

static void test_instances_are_independent(void){
    baseline_t front;
    baseline_t back;
    baseline_init(&front);
    baseline_init(&back);
    feed(&front, FLOOR, BASELINE_WARMUP_WINDOWS);
    feed(&back, -450, BASELINE_WARMUP_WINDOWS);
    CHECK_EQ_INT(baseline_dbm10(&front), FLOOR);
    CHECK_EQ_INT(baseline_dbm10(&back), -450);
}

static void test_extreme_levels(void){
    baseline_t baseline;
    baseline_init(&baseline);
    feed(&baseline, -747, 100000);
    CHECK_EQ_INT(baseline_dbm10(&baseline), -747);
    baseline_init(&baseline);
    feed(&baseline, 321, 100000);
    CHECK_EQ_INT(baseline_dbm10(&baseline), 321);
}

int main(void){
    test_not_ready_until_warmup_is_complete();
    test_constant_floor_stays_put();
    test_warmup_takes_the_mean();
    test_rises_slowly();
    test_ignores_a_short_excursion();
    test_falls_fast_without_overshoot();
    test_does_not_follow_a_dive();
    test_follows_slow_drift();
    test_a_signal_present_at_power_on_becomes_the_baseline();
    test_instances_are_independent();
    test_extreme_levels();
    return harness_exit();
}

