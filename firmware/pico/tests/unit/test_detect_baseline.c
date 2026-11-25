#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR 856 // -52.4 dBm
#define LOUD 1714 // -30 dBm

static detect_state_t feed(detect_t *detect, uint16_t front, uint16_t back){
    static uint32_t t = 0;
    detect_window_t window = { .t_ms = t, .n_blocks = WINDOW_BLOCKS, .front_mean = front, .back_mean = back };
    t += 100;
    return detect_step(detect, &window);
}

static void send_empty(detect_t *detect){
    detect_window_t empty = { .n_blocks = 0 };
    detect_step(detect, &empty);
}

// start a detector whose ambient levels are front/back, with a clean history
static void start_in(detect_t *detect, uint16_t front, uint16_t back){
    detect_init(detect);
    for(int i = 0; i < BASELINE_WARMUP_WINDOWS; i++){
        feed(detect, front, back);
    }
    send_empty(detect);
}

static void test_each_sector_learns_its_own_level(void){
    detect_t detect;
    start_in(&detect, FLOOR, 950);
    CHECK_EQ_INT(baseline_dbm10(&detect.front.baseline), -524);
    CHECK_EQ_INT(baseline_dbm10(&detect.back.baseline), -499);
}

static void test_a_noisy_ambient_raises_the_bar(void){
    detect_t detect;
    start_in(&detect, 1000, 1000); // ambient -48.6 dBm

    for(uint32_t window = 0; window < 80; window++){ // rises, but stays under ambient + 2.4 dB
        CHECK_EQ_INT(feed(&detect, (uint16_t)(1000 + window), (uint16_t)(1000 + window)), DETECT_IDLE);
    }
}

static void test_a_quiet_board_detects_weaker_signals(void){
    detect_t detect;
    start_in(&detect, 800, 800); // ambient -53.9 dBm

    for(uint32_t window = 1; window <= 90; window++){ // under the old fixed -50 dBm until window 68
        uint16_t counts = (uint16_t)(880 + (window - 1));
        detect_state_t state = feed(&detect, counts, counts);
        if(window < SLOPE_WINDOWS){
            CHECK_EQ_INT(state, DETECT_IDLE);
        }
        else if(window < SLOPE_WINDOWS + CONFIRM_WINDOWS - 1){
            CHECK_EQ_INT(state, DETECT_WATCH);
        }
        else{
            CHECK_EQ_INT(state, DETECT_ALERT);
        }
    }
}

static void test_a_noisy_board_does_not_hide_the_other(void){
    detect_t detect;
    detect_state_t state = DETECT_IDLE;
    start_in(&detect, FLOOR, 1086); // the back board reads 6 dB high

    for(uint32_t window = 1; window <= 79; window++){ // the usual ramp, seen by the front only
        state = feed(&detect, (uint16_t)(1000 + 2 * (window - 1)), 1086);
    }
    CHECK_EQ_INT(state, DETECT_ALERT);
}

static void test_baseline_is_frozen_during_watch_and_alert(void){
    detect_t detect;
    start_in(&detect, FLOOR, FLOOR);

    for(int i = 0; i < 6000; i++){ // 10 minutes of a loud source
        feed(&detect, LOUD, LOUD);
    }
    CHECK_EQ_INT(detect.state, DETECT_ALERT);
    CHECK_EQ_INT(baseline_dbm10(&detect.front.baseline), -524); // one window may be learned before WATCH
    CHECK_EQ_INT(baseline_dbm10(&detect.back.baseline), -524);
}

static void test_baseline_learns_while_idle(void){
    detect_t detect;
    start_in(&detect, FLOOR, FLOOR);

    for(int i = 0; i < 6000; i++){ // 10 minutes at a slightly higher, quiet level
        CHECK_EQ_INT(feed(&detect, 900, 900), DETECT_IDLE);
    }
    CHECK_EQ_INT(baseline_dbm10(&detect.front.baseline), -512);
}

static void test_an_empty_window_keeps_the_baseline(void){
    detect_t detect;
    start_in(&detect, 950, FLOOR);
    send_empty(&detect);
    CHECK_EQ_INT(baseline_dbm10(&detect.front.baseline), -499);
    CHECK_EQ_INT(baseline_ready(&detect.front.baseline), 1);
}

int main(void){
    test_each_sector_learns_its_own_level();
    test_a_noisy_ambient_raises_the_bar();
    test_a_quiet_board_detects_weaker_signals();
    test_a_noisy_board_does_not_hide_the_other();
    test_baseline_is_frozen_during_watch_and_alert();
    test_baseline_learns_while_idle();
    test_an_empty_window_keeps_the_baseline();
    return harness_exit();
}
