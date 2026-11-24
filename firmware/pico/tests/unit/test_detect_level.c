#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#include <string.h>

static detect_state_t feed(detect_t *detect, uint16_t front, uint16_t back) {
    static uint32_t t = 0;
    detect_window_t window = {.t_ms = t, .n_blocks = WINDOW_BLOCKS, .front_mean = front, .back_mean = back};
    t += 100;
    return detect_step(detect, &window);
}

#define FLOOR 856 // 0.69 V idle, -52.4 dBm
#define LOUD 1714 // exactly -30 dBm

static detect_state_t feed_n(detect_t *detect, uint16_t n_blocks, uint16_t front, uint16_t back) {
    detect_state_t state = DETECT_IDLE;
    for (uint16_t i = 0; i < n_blocks; i++) {
        state = feed(detect, front, back);
    }
    return state;
}

static void test_floor_stays_idle(void){
    detect_t detect;
    detect_init(&detect);
    for(int i = 0; i < 100; i++){
        CHECK_EQ_INT(feed(&detect, FLOOR, FLOOR), DETECT_IDLE);
    }
}

static void test_just_before_confirm_is_watch(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS - 1, LOUD, LOUD), DETECT_WATCH);
}

static void test_confirm_window_gives_alert(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS, LOUD, LOUD), DETECT_ALERT);
}

static void test_alert_holds_while_signal_stays(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, CONFIRM_WINDOWS, LOUD, LOUD);
    for (int i = 0; i < 5; i++){
        CHECK_EQ_INT(feed(&detect, LOUD, LOUD), DETECT_ALERT);
    }
}

static void test_miss_resets_count(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, CONFIRM_WINDOWS - 1, LOUD, LOUD);
    CHECK_EQ_INT(feed(&detect, FLOOR, FLOOR), DETECT_IDLE);
    CHECK_EQ_INT(feed_n(&detect, CONFIRM_WINDOWS - 1, LOUD, LOUD), DETECT_WATCH); // not ALERT
}

static void test_miss_drops_alert(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, CONFIRM_WINDOWS, LOUD, LOUD);
    CHECK_EQ_INT(feed(&detect, FLOOR, FLOOR), DETECT_IDLE);
}

static void test_boundary_just_below_level(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, 1712, 1712), DETECT_IDLE); // -301 deci-dBm
}

static void test_each_sector_alone(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, FLOOR, LOUD), DETECT_WATCH); // back only
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, LOUD, FLOOR), DETECT_WATCH); // front only
}

static void test_louder_sector_wins(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, 1000, LOUD), DETECT_WATCH);
}

static void test_empty_window_is_a_miss(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, 10, LOUD, LOUD);
    detect_window_t empty = { .t_ms = 0, .n_blocks = 0, .front_mean = LOUD, .back_mean = LOUD };
    CHECK_EQ_INT(detect_step(&detect, &empty), DETECT_IDLE);
    CHECK_EQ_INT(feed(&detect, LOUD, LOUD), DETECT_WATCH); // restarts count to 1
}

static void test_init_resets_counter(void){
    detect_t detect;
    memset(&detect, 0xA5, sizeof(detect));
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, LOUD, LOUD), DETECT_WATCH);
}

static void test_first_hit_is_watch(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, LOUD, LOUD), DETECT_WATCH);
}

static void test_boundary_at_level(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(feed(&detect, 1713, 1713), DETECT_WATCH); // -300 deci-dBm
}

int main(void){
    test_floor_stays_idle();
    test_first_hit_is_watch();
    test_just_before_confirm_is_watch();
    test_confirm_window_gives_alert();
    test_alert_holds_while_signal_stays();
    test_miss_resets_count();
    test_miss_drops_alert();
    test_boundary_just_below_level();
    test_boundary_at_level();
    test_each_sector_alone();
    test_louder_sector_wins();
    test_empty_window_is_a_miss();
    test_init_resets_counter();
    return harness_exit();
}
