#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#include <string.h>

#define QUIET_DETECTABLE 1024 // -48 dBm: above MIN_DETECT, but below alert level

static detect_state_t feed(detect_t *detect, uint16_t counts){
    static uint32_t t = 0;
    detect_window_t window = { .t_ms = t, .n_blocks = WINDOW_BLOCKS, .front_mean = counts, .back_mean = counts };
    t += 100;
    return detect_step(detect, &window);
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

static void test_constant_signal_never_trends(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);

    for(int i = 0; i < 300; i++){
        CHECK_EQ_INT(feed(&detect, QUIET_DETECTABLE), DETECT_IDLE);
    }
}

static void test_ramp_first_alert_at_window_79(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);

    for(uint32_t window = 1; window <= 120; window++){
        detect_state_t state = feed(&detect, (uint16_t)(1000 + 2 * (window - 1)));
        if (window < SLOPE_WINDOWS) {
            CHECK_EQ_INT(state, DETECT_IDLE);
        }
        else if(window < SLOPE_WINDOWS + CONFIRM_WINDOWS - 1){
            CHECK_EQ_INT(state, DETECT_WATCH);
        }
        else {
            CHECK_EQ_INT(state, DETECT_ALERT);
        }
    }
}

static void test_slow_ramp_never_alerts(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    for(uint32_t window = 0; window < 400; window++){
        CHECK_EQ_INT(feed(&detect, (uint16_t)(1024 + window / 5)), DETECT_IDLE);
    }
}

static void test_falling_ramp_never_alerts(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    for(uint32_t window = 0; window < 300; window++){
        CHECK_EQ_INT(feed(&detect, (uint16_t)(1700 - 2 * window)), DETECT_IDLE);
    }
}

static void test_ramp_below_min_detect_never_alerts(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    for(uint32_t window = 0; window < 100; window++){
        CHECK_EQ_INT(feed(&detect, (uint16_t)(800 + window)), DETECT_IDLE);
    }
}

static void test_empty_window_clears_history(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    uint32_t window = 0;
    for(; window < 49; window++){
        feed(&detect, (uint16_t)(1000 + 2 * window));
    }
    detect_window_t empty = { .t_ms = 0, .n_blocks = 0, .front_mean = 4000, .back_mean = 4000 };
    CHECK_EQ_INT(detect_step(&detect, &empty), DETECT_IDLE);
    for (int i = 0; i < 49; i++, window++){
        CHECK_EQ_INT(feed(&detect, (uint16_t)(1000 + 2 * window)), DETECT_IDLE);
    }
    CHECK_EQ_INT(feed(&detect, (uint16_t)(1000 + 2 * window)), DETECT_WATCH);
}

static void test_absolute_rule_ignores_slope(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    for (uint32_t window = 1; window <= 60; window++){
        detect_state_t state = feed(&detect, (uint16_t)(4000 - 10 * window));
        if (window >= CONFIRM_WINDOWS){
            CHECK_EQ_INT(state, DETECT_ALERT);
        }
    }
}

static void test_noisy_ramp_still_alerts(void){
    detect_t detect;
    detect_init(&detect);
    prime(&detect);
    uint32_t first_alert = 0;
    for (uint32_t window = 1; window <= 150 && first_alert == 0; window++){
        int noise = (window % 2) ? 3 : -3;
        if (feed(&detect, (uint16_t)(1000 + 2 * (int)(window - 1) + noise)) == DETECT_ALERT){
            first_alert = window;
        }
    }
    CHECK(first_alert != 0);
    CHECK(first_alert >= 79 && first_alert <= 90);
}

static void test_init_from_garbage_resets_history(void){
    detect_t detect;
    memset(&detect, 0xA5, sizeof detect);
    detect_init(&detect);
    prime(&detect);
    for (uint32_t window = 1; window <= 50; window++) {
        detect_state_t state = feed(&detect, (uint16_t)(1000 + 2 * (int)(window - 1)));
        CHECK_EQ_INT(state, window < SLOPE_WINDOWS ? DETECT_IDLE : DETECT_WATCH);
    }
}

int main(void){
    test_constant_signal_never_trends();
    test_ramp_first_alert_at_window_79();
    test_slow_ramp_never_alerts();
    test_falling_ramp_never_alerts();
    test_ramp_below_min_detect_never_alerts();
    test_empty_window_clears_history();
    test_absolute_rule_ignores_slope();
    test_noisy_ramp_still_alerts();
    test_init_from_garbage_resets_history();
    return harness_exit();
}