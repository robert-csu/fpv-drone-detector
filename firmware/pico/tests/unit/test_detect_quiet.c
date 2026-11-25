#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR 856

static detect_window_t bursty(uint16_t front_quiet, uint16_t back_quiet){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = 2000, .back_mean = 2000, .front_gap_permille = 500, .back_gap_permille = 500, .front_quiet = front_quiet, .back_quiet = back_quiet };
    return window;
}

static uint32_t first_alert(uint16_t start, uint16_t step, int front, uint32_t empty_at){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t w = 1; w <= 200; w++){
        uint16_t quiet = w <= 10 ? FLOOR : (uint16_t)(start + step * (w - 11));
        detect_window_t window = bursty(front ? quiet : FLOOR, front ? FLOOR : quiet);
        if(w == empty_at){
            window.n_blocks = 0;
        }
        if(detect_step(&detect, &window) == DETECT_ALERT){
            return w;
        }
    }
    return 0;
}

static void test_strong_quiet_level_alerts(void){
    CHECK_EQ_INT(first_alert(1800, 0, 1, 0), 10 + CONFIRM_WINDOWS);
    CHECK_EQ_INT(first_alert(1800, 0, 0, 0), 10 + CONFIRM_WINDOWS);
}

static void test_quiet_floor_under_bursts_never_alerts(void){
    CHECK_EQ_INT(first_alert(FLOOR, 0, 1, 0), 0);
}

static void test_rising_quiet_level_alerts(void){
    CHECK(first_alert(FLOOR, 2, 1, 0) != 0);
    CHECK(first_alert(FLOOR, 2, 0, 0) != 0);
}

static void test_empty_window_clears_the_quiet_history(void){
    CHECK(first_alert(FLOOR, 2, 1, 60) > first_alert(FLOOR, 2, 1, 0));
    CHECK(first_alert(FLOOR, 2, 0, 60) > first_alert(FLOOR, 2, 0, 0));
}

static void test_zero_means_no_quiet_level(void){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t w = 0; w < 50; w++){
        detect_window_t window = bursty(0, 0);
        CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
    }
    CHECK_EQ_INT(detect.front_quiet.history_n, 0);
    CHECK_EQ_INT(detect.back_quiet.history_n, 0);
}

int main(void){
    test_strong_quiet_level_alerts();
    test_quiet_floor_under_bursts_never_alerts();
    test_rising_quiet_level_alerts();
    test_empty_window_clears_the_quiet_history();
    test_zero_means_no_quiet_level();
    return harness_exit();
}
