#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define LOUD 1714 // exactly -30 dBm, at the alert level
#define QUIET 900 // well below the alert level

static detect_state_t feed(detect_t *detect, uint16_t front, uint16_t back, uint16_t front_gap, uint16_t back_gap){
    static uint32_t t = 0;
    detect_window_t window = { .t_ms = t, .n_blocks = WINDOW_BLOCKS, .front_mean = front, .back_mean = back, .front_gap_permille = front_gap, .back_gap_permille = back_gap };
    t += 100;
    return detect_step(detect, &window);
}

static detect_state_t feed_n(detect_t *detect, uint32_t n_windows, uint16_t front, uint16_t back, uint16_t front_gap, uint16_t back_gap){
    detect_state_t state = DETECT_IDLE;
    for(uint32_t i = 0; i < n_windows; i++){
        state = feed(detect, front, back, front_gap, back_gap);
    }
    return state;
}

// 1 s of idle floor so the baseline is the floor, then an empty window to clear the history
static void prime(detect_t *detect){
    detect_window_t quiet = { .n_blocks = WINDOW_BLOCKS, .front_mean = 856, .back_mean = 856 };
    for(int i = 0; i < BASELINE_WARMUP_WINDOWS; i++){
        detect_step(detect, &quiet);
    }
    detect_window_t empty = { .n_blocks = 0 };
    detect_step(detect, &empty);
}

static void test_continuous_loud_still_alerts(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS, LOUD, LOUD, 0, 0), DETECT_ALERT);
}

static void test_gap_at_the_limit_qualifies(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS, LOUD, LOUD, GAP_MAX_PERMILLE, GAP_MAX_PERMILLE), DETECT_ALERT);
}

static void test_gap_above_the_limit_never_qualifies(void){
    detect_t detect;
    detect_init(&detect);

    for(int i = 0; i < 200; i++){
        CHECK_EQ_INT(feed(&detect, LOUD, LOUD, GAP_MAX_PERMILLE + 1, GAP_MAX_PERMILLE + 1), DETECT_IDLE);
    }
}

static void test_all_gap_never_qualifies(void){
    detect_t detect;
    detect_init(&detect);

    for(int i = 0; i < 200; i++){
        CHECK_EQ_INT(feed(&detect, 4000, 4000, 1000, 1000), DETECT_IDLE);
    }
}

static void test_missing_gap_information_means_continuous(void){
    detect_t detect;
    detect_init(&detect);
    detect_window_t window = { .t_ms = 0, .n_blocks = WINDOW_BLOCKS, .front_mean = LOUD, .back_mean = LOUD };

    for(uint32_t i = 0; i < CONFIRM_WINDOWS; i++){
        detect_step(&detect, &window);
    }
    CHECK_EQ_INT(detect.state, DETECT_ALERT);
}

static void test_the_louder_sector_gap_is_used(void){
    detect_t detect;

    // front louder and bursty, back quiet and continuous: the quiet sector does not rescue it
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, 100, LOUD, QUIET, 500, 0), DETECT_IDLE);

    // back louder and bursty, front quiet and continuous
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, 100, QUIET, LOUD, 0, 500), DETECT_IDLE);

    // the loud sector is continuous and the quiet one is bursty: the quiet one's gap is irrelevant
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS, LOUD, QUIET, 0, 900), DETECT_ALERT);
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS, QUIET, LOUD, 900, 0), DETECT_ALERT);
}

static void test_trend_rule_is_gated_too(void){
    detect_t bursty;
    detect_t steady;
    detect_init(&bursty);
    detect_init(&steady);

    for(uint32_t window = 0; window < 150; window++){
        uint16_t counts = (uint16_t)(1000 + 2 * window); // the +2 counts/window ramp
        CHECK_EQ_INT(feed(&bursty, counts, counts, GAP_MAX_RISING_PERMILLE + 1, GAP_MAX_RISING_PERMILLE + 1), DETECT_IDLE); // rising but bursty: never
        feed(&steady, counts, counts, 0, 0);
    }
    CHECK_EQ_INT(steady.state, DETECT_ALERT); // same ramp, continuous: alerts
}

static void test_a_bursty_window_resets_the_count(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, CONFIRM_WINDOWS - 1, LOUD, LOUD, 0, 0);
    CHECK_EQ_INT(feed(&detect, LOUD, LOUD, 500, 500), DETECT_IDLE);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS - 1, LOUD, LOUD, 0, 0), DETECT_WATCH); // not ALERT
}

static void test_empty_window_ignores_the_gap(void){
    detect_t detect;
    detect_init(&detect);
    detect_window_t window = { .t_ms = 0, .n_blocks = 0, .front_mean = LOUD, .back_mean = LOUD, .front_gap_permille = 0, .back_gap_permille = 0 };
    CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
}

// design choice: bursty windows still feed the level history, so once the signal
// turns continuous the trend rule can qualify at once
static void test_history_keeps_updating_while_gated(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    uint32_t window = 0;

    for(; window < SLOPE_WINDOWS; window++){
        feed(&detect, (uint16_t)(1000 + 2 * window), (uint16_t)(1000 + 2 * window), GAP_MAX_RISING_PERMILLE + 1, GAP_MAX_RISING_PERMILLE + 1);
    }
    CHECK_EQ_INT(detect.state, DETECT_IDLE);
    CHECK_EQ_INT(feed(&detect, (uint16_t)(1000 + 2 * window), (uint16_t)(1000 + 2 * window), 0, 0), DETECT_WATCH);
}

int main(void){
    test_continuous_loud_still_alerts();
    test_gap_at_the_limit_qualifies();
    test_gap_above_the_limit_never_qualifies();
    test_all_gap_never_qualifies();
    test_missing_gap_information_means_continuous();
    test_the_louder_sector_gap_is_used();
    test_trend_rule_is_gated_too();
    test_a_bursty_window_resets_the_count();
    test_empty_window_ignores_the_gap();
    test_history_keeps_updating_while_gated();
    return harness_exit();
}
