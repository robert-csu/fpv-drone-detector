#include "../harness.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR_DBM10 (-524)
#define SMALL_RISE 18 // 1.8 dB: under the fixed 2.4 dB margin, over the 1.2 dB minimum

static detect_state_t feed(detect_t *detect, int32_t level_dbm10){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = dbm10_to_adc(level_dbm10), .back_mean = dbm10_to_adc(FLOOR_DBM10) };
    return detect_step(detect, &window);
}

static void learn_then_rise(detect_t *detect){
    detect_init(detect);
    for(int i = 0; i < 400; i++){
        feed(detect, FLOOR_DBM10);
    }
    for(int i = 1; i <= 29; i++){
        feed(detect, FLOOR_DBM10 + (i < 9 ? 2 * i : SMALL_RISE));
    }
}

static void test_a_quiet_floor_allows_a_smaller_rise(void){
    detect_t detect;
    learn_then_rise(&detect);
    CHECK(detect.qualifying > 0);
}

static void test_a_window_back_at_the_floor_does_not_count(void){
    detect_t detect;
    learn_then_rise(&detect);
    uint32_t before = detect.qualifying;
    CHECK(before > MISS_PENALTY);
    feed(&detect, FLOOR_DBM10); // the 1 s average is still high
    CHECK_EQ_INT(detect.qualifying, before - MISS_PENALTY);
}

static void test_before_enough_is_learned_the_old_margin_applies(void){
    detect_t detect;
    detect_init(&detect);
    for(int i = 0; i < 60; i++){
        feed(&detect, FLOOR_DBM10);
    }
    for(int i = 1; i <= 29; i++){
        CHECK_EQ_INT(feed(&detect, FLOOR_DBM10 + (i < 9 ? 2 * i : SMALL_RISE)), DETECT_IDLE);
    }
}

int main(void){
    test_a_quiet_floor_allows_a_smaller_rise();
    test_a_window_back_at_the_floor_does_not_count();
    test_before_enough_is_learned_the_old_margin_applies();
    return harness_exit();
}
