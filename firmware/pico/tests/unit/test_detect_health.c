#include "../harness.h"
#include "../../core/health.h"

#define FLOOR 856
#define STRONG 1800

static detect_t detect;
static health_t health;

static void start(void){
    detect_init(&detect);
    health_init(&health);
}

static detect_state_t feed(uint32_t n, uint16_t front, uint16_t back){
    detect_state_t state = DETECT_IDLE;
    for(uint32_t i = 0; i < n; i++){
        detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = front, .back_mean = back };
        health_apply(&health, &window);
        state = detect_step(&detect, &window);
    }
    return state;
}

static void test_changes_are_reported_per_sector(void){
    start();
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = 0, .back_mean = FLOOR };
    int changed = 0;
    for(int i = 0; i < HEALTH_FAIL_WINDOWS; i++){
        changed |= health_apply(&health, &window);
    }
    CHECK_EQ_INT(changed, HEALTH_FRONT_CHANGED);
    CHECK_EQ_INT(window.front_fault, 1);
    CHECK_EQ_INT(window.back_fault, 0);
}

static void test_a_railed_sector_never_alerts(void){
    start();
    for(int i = 0; i < 200; i++){
        CHECK(feed(1, 4095, FLOOR) != DETECT_ALERT);
    }
    CHECK_EQ_INT(health.front.reason, HEALTH_RAILED);
}

static void test_the_other_sector_still_alerts(void){
    start();
    feed(50, 0, FLOOR);
    CHECK_EQ_INT(feed(CONFIRM_WINDOWS, 0, STRONG), DETECT_ALERT);
    start();
    feed(50, FLOOR, 0);
    CHECK_EQ_INT(feed(CONFIRM_WINDOWS, STRONG, 0), DETECT_ALERT);
}

static void test_both_dead_is_degraded_not_an_alert(void){
    start();
    CHECK_EQ_INT(feed(HEALTH_FAIL_WINDOWS, 4095, 4095), DETECT_DEGRADED);
    CHECK_EQ_INT(feed(200, 4095, 4095), DETECT_DEGRADED);
    CHECK_EQ_INT(detect.qualifying, 0);
}

static void test_a_sector_failing_during_an_alert(void){
    start();
    CHECK_EQ_INT(feed(CONFIRM_WINDOWS, STRONG, FLOOR), DETECT_ALERT);
    feed(HEALTH_FAIL_WINDOWS + 20, 0, FLOOR); // front unplugged
    CHECK_EQ_INT(detect.state, DETECT_IDLE);
}

static void test_a_recovered_sector_starts_fresh_and_works(void){
    start();
    feed(50, 0, FLOOR);
    CHECK_EQ_INT(detect.front.history_n, 0);
    feed(HEALTH_RECOVER_WINDOWS + 20, FLOOR, FLOOR);
    CHECK_EQ_INT(health.front.reason, HEALTH_OK);
    CHECK_EQ_INT(detect.state, DETECT_IDLE);
    CHECK_EQ_INT(feed(CONFIRM_WINDOWS, STRONG, FLOOR), DETECT_ALERT);
}

static void test_an_empty_window_changes_no_verdict(void){
    start();
    detect_window_t empty = { .n_blocks = 0 }; // means of 0, but nothing was measured
    for(int i = 0; i < 50; i++){
        CHECK_EQ_INT(health_apply(&health, &empty), 0);
    }
    CHECK_EQ_INT(health.front.reason, HEALTH_OK);
}

int main(void){
    test_changes_are_reported_per_sector();
    test_a_railed_sector_never_alerts();
    test_the_other_sector_still_alerts();
    test_both_dead_is_degraded_not_an_alert();
    test_a_sector_failing_during_an_alert();
    test_a_recovered_sector_starts_fresh_and_works();
    test_an_empty_window_changes_no_verdict();
    return harness_exit();
}