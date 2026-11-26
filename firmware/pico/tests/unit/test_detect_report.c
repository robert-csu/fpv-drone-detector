#include "../harness.h"
#include "../../core/calib.h"
#include "../../core/detect.h"

#define FLOOR_DBM10 (-524)

static detect_t detect;

static void feed(int32_t front_dbm10, int32_t back_dbm10){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = dbm10_to_adc(front_dbm10), .back_mean = dbm10_to_adc(back_dbm10) };
    detect_step(&detect, &window);
}

static void test_the_level_is_the_stronger_sector(void){
    detect_init(&detect);
    feed(-200, FLOOR_DBM10);
    CHECK_NEAR(detect.level, -200, 1);
    feed(FLOOR_DBM10, -300);
    CHECK_NEAR(detect.level, -300, 1);
}

static void test_a_steady_signal_has_no_rise(void){
    detect_init(&detect);
    for(int i = 0; i < 100; i++){
        feed(-200, FLOOR_DBM10);
    }
    CHECK_EQ_INT(detect.slope, 0);
}

static void test_a_ramp_reports_its_rate(void){
    detect_init(&detect);
    for(int i = 0; i < 60; i++){
        feed(FLOOR_DBM10, FLOOR_DBM10);
    }
    for(int i = 0; i < 100; i++){
        feed(-500 + 2 * i, FLOOR_DBM10);
    }
    CHECK_NEAR(detect.slope, 2000, 100);
}

int main(void){
    test_the_level_is_the_stronger_sector();
    test_a_steady_signal_has_no_rise();
    test_a_ramp_reports_its_rate();
    return harness_exit();
}
