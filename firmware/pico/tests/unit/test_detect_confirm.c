#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define STRONG 1800

static detect_t detect;

static detect_state_t feed(uint32_t n){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = STRONG, .back_mean = 856 };
    detect_state_t state = detect.state;
    for(uint32_t i = 0; i < n; i++){
        state = detect_step(&detect, &window);
    }
    return state;
}

static void test_the_normal_confirm_window(void){
    detect_init(&detect);
    CHECK_EQ_INT(feed(CONFIRM_WINDOWS - 1), DETECT_WATCH);
    CHECK_EQ_INT(feed(1), DETECT_ALERT);
}

static void test_without_an_imu_it_takes_twice_as_long(void){
    detect_init(&detect);
    detect_set_imu_lost(&detect, 1);
    CHECK_EQ_INT(feed(2 * CONFIRM_WINDOWS - 1), DETECT_WATCH);
    CHECK_EQ_INT(feed(1), DETECT_ALERT);
}

static void test_the_imu_coming_back_mid_count(void){
    detect_init(&detect);
    detect_set_imu_lost(&detect, 1);
    feed(CONFIRM_WINDOWS + 10);
    detect_set_imu_lost(&detect, 0);
    CHECK_EQ_INT(detect.qualifying, CONFIRM_WINDOWS);
    CHECK_EQ_INT(feed(1), DETECT_ALERT);
}

static void test_init_restores_the_normal_window(void){
    detect_set_imu_lost(&detect, 1);
    detect_init(&detect);
    CHECK_EQ_INT(feed(CONFIRM_WINDOWS), DETECT_ALERT);
}

int main(void){
    test_the_normal_confirm_window();
    test_without_an_imu_it_takes_twice_as_long();
    test_the_imu_coming_back_mid_count();
    test_init_restores_the_normal_window();
    return harness_exit();
}