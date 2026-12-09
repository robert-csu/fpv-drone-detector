#include "../harness.h"
#include "../../core/app.h"
#include "../../core/calib.h"

#include <string.h>

#define FLOOR 856
#define STRONG 1800

static app_t app;
static uint32_t now_ms;
static log_status_t counters;

static char printed[400][160];
static uint32_t n_printed, n_events, n_windows;

static void print(void *context, const char *line){
    (void)context;
    if(n_printed < 400){
        strncpy(printed[n_printed], line, 159);
        n_printed++;
    }
}

static void store(void *context, log_area_id_t area, const uint8_t slot[LOG_SLOT_SIZE]){
    (void)context;
    CHECK_EQ_INT(log_check(slot), 1);
    n_events += area == LOG_AREA_EVENTS;
    n_windows += area == LOG_AREA_WINDOWS;
}

static void forget(void){
    n_printed = n_events = n_windows = 0;
}

static uint32_t said(const char *text){
    uint32_t count = 0;
    for(uint32_t i = 0; i < n_printed; i++){
        count += strstr(printed[i], text) != NULL;
    }
    return count;
}

static void start(void){
    forget();
    now_ms = 0;
    memset(&counters, 0, sizeof(counters));
    app_hooks_t hooks = { print, store, NULL };
    app_init(&app, hooks, BOOT_POWER_ON, 3);
}

static int imu_tick(int16_t az){
    imu_sample_t sample = { 0, 0, az, 0, 0, (int16_t)(now_ms / 10 % 3) };
    return app_imu(&app, 1, &sample, now_ms);
}

static int tick(uint16_t front, uint16_t back, int imu_works){
    int resets = 0;
    for(int i = 0; i < 10; i++){
        if(imu_works){
            resets += imu_tick(IMU_ONE_G_LSB);
        }
        else{
            imu_sample_t none = { 0, 0, 0, 0, 0, 0 };
            resets += app_imu(&app, 0, &none, now_ms);
        }
        app_outputs(&app, now_ms);
        now_ms += 10;
    }
    detect_window_t window = { .t_ms = now_ms, .n_blocks = WINDOW_BLOCKS, .front_mean = front, .back_mean = back };
    app_window(&app, &window, &counters);
    return resets;
}

static void run(uint32_t windows, uint16_t front, uint16_t back){
    for(uint32_t i = 0; i < windows; i++){
        tick(front, back, 1);
    }
}

static uint32_t beeps(uint32_t from_ms, uint32_t span_ms){
    uint32_t count = 0;
    int was = 0;
    for(uint32_t t = from_ms; t < from_ms + span_ms; t += 10){
        int on = app_outputs(&app, t).beeper;
        count += on && !was;
        was = on;
    }
    return count;
}

static void test_the_start_is_logged(void){
    start();
    CHECK_EQ_INT(said("# BOOT number=3 reason=power-on"), 1);
    CHECK_EQ_INT(n_events, 1);
    run(1, FLOOR, FLOOR);
    CHECK_EQ_INT(said("# STATUS"), 1);
    forget();
    run(100, FLOOR, FLOOR);
    CHECK_EQ_INT(said("# STATUS"), 0);
}

static void test_an_alert_drives_the_outputs_and_is_logged_once(void){
    start();
    run(20, FLOOR, FLOOR);
    forget();
    run(CONFIRM_WINDOWS + 5, STRONG, FLOOR);
    CHECK_EQ_INT(said("tier=3"), 1);
    CHECK_EQ_INT(app.tier, TIER_3);
    CHECK(app_outputs(&app, 10500).motor);
    CHECK_EQ_INT(beeps(10000, 1000), 4);
}

static void test_a_dead_board_is_logged_and_chirps(void){
    start();
    run(20, FLOOR, FLOOR);
    forget();
    run(HEALTH_FAIL_WINDOWS, 0, FLOOR);
    CHECK_EQ_INT(said("rf-front=1"), 1);
    uint32_t since = app.fault_since;
    CHECK_EQ_INT(beeps(since, 1000), 3);
    CHECK_EQ_INT(beeps(since + 1000, FAULT_REPEAT_MS - 1000), 0);
    CHECK_EQ_INT(beeps(since + FAULT_REPEAT_MS, 1000), 3);
    run(HEALTH_RECOVER_WINDOWS, FLOOR, FLOOR);
    CHECK_EQ_INT(said("rf-front=0"), 1);
    CHECK_EQ_INT(beeps(now_ms, 1000), 0);
}

static void test_a_threat_beep_wins_over_a_fault(void){
    start();
    run(20, FLOOR, FLOOR);
    run(HEALTH_FAIL_WINDOWS, 0, FLOOR);
    app.tier = TIER_3;
    CHECK_EQ_INT(beeps(app.fault_since, 1000), 4);
}

static void test_a_lost_imu_is_reset_then_given_up(void){
    start();
    run(20, FLOOR, FLOOR);
    CHECK_EQ_INT(said("imu-calibrated"), 1);
    forget();
    int resets = 0;
    for(int i = 0; i < 55; i++){
        resets += tick(FLOOR, FLOOR, 0);
    }
    CHECK(resets >= 9);
    CHECK_EQ_INT(said("imu-lost"), 1);
    CHECK_EQ_INT(app.detect.confirm, CONFIRM_WINDOWS_NO_IMU);
    CHECK(app.faulty);
    CHECK_EQ_INT(beeps(app.fault_since, 1000), 3);

    app.turned = 1;
    forget();
    run(5, FLOOR, FLOOR);
    CHECK_EQ_INT(said("imu-back"), 1);
    CHECK_EQ_INT(app.detect.confirm, CONFIRM_WINDOWS);
    CHECK(!app.faulty);
    CHECK(!imu_turned(&app.imu_feat));
}

static void test_an_empty_window_does_not_count(void){
    start();
    run(20, FLOOR, FLOOR);
    run(CONFIRM_WINDOWS - 1, STRONG, FLOOR);
    detect_window_t lost = { .t_ms = now_ms };
    app_window(&app, &lost, &counters);
    CHECK_EQ_INT(app.tier, TIER_NONE);
}

static void test_full_records_are_kept_only_while_walking(void){
    start();
    run(20, FLOOR, FLOOR);
    forget();
    run(50, FLOOR, FLOOR);
    CHECK_EQ_INT(n_windows, 0);
    for(int step = 0; step < 10; step++){
        for(int i = 0; i < 50; i++){
            imu_tick((int16_t)(i < 10 ? IMU_ONE_G_LSB + 1500 : IMU_ONE_G_LSB));
            now_ms += 10;
        }
        detect_window_t window = { .t_ms = now_ms, .n_blocks = WINDOW_BLOCKS, .front_mean = FLOOR, .back_mean = FLOOR };
        app_window(&app, &window, &counters);
    }
    CHECK(n_windows >= 6);
}

static void test_sign_of_life_replaces_records(void){
    start();
    run(20, FLOOR, FLOOR);
    CHECK_EQ_INT(app_command(&app, 'm', now_ms), COMMAND_NONE);
    forget();
    run(30, FLOOR, FLOOR);
    CHECK_EQ_INT(said("# front 0.69V"), 3);
    CHECK_EQ_INT(n_printed, 3);
    app_command(&app, 'm', now_ms);
    forget();
    run(3, FLOOR, FLOOR);
    CHECK_EQ_INT(said("# front"), 0);
    CHECK_EQ_INT(n_printed, 3);
}

static void test_the_bench_tier_steps_round_and_ends(void){
    start();
    run(20, FLOOR, FLOOR);
    app_command(&app, 't', now_ms);
    CHECK_EQ_INT(app.test_tier, TIER_1);
    app_command(&app, 't', now_ms);
    app_command(&app, 't', now_ms);
    CHECK_EQ_INT(app.test_tier, TIER_3);
    CHECK_EQ_INT(beeps(now_ms, 1000), 4);
    app_outputs(&app, now_ms + APP_TEST_TIER_MS);
    CHECK_EQ_INT(app.test_tier, TIER_NONE);
    for(int i = 0; i < 4; i++){
        app_command(&app, 't', now_ms);
    }
    CHECK_EQ_INT(app.test_tier, TIER_NONE);
    CHECK_EQ_INT(app.tier, TIER_NONE);
}

static void test_a_silent_alert_is_logged_but_not_sounded(void){
    start();
    app.silent = 1;
    run(20, FLOOR, FLOOR);
    forget();
    run(CONFIRM_WINDOWS + 5, STRONG, FLOOR);
    CHECK_EQ_INT(said("tier=3"), 1);
    CHECK(n_events > 0);
    CHECK_EQ_INT(app.tier, TIER_3);
    CHECK_EQ_INT(app_outputs(&app, 10500).motor, 0);
    CHECK_EQ_INT(app.motor_on, 0);
    CHECK_EQ_INT(beeps(10000, 1000), 0);
}

static void test_a_silent_fault_is_logged_but_not_chirped(void){
    start();
    app.silent = 1;
    run(20, FLOOR, FLOOR);
    forget();
    run(HEALTH_FAIL_WINDOWS, 0, FLOOR);
    CHECK_EQ_INT(said("rf-front=1"), 1);
    CHECK(app.faulty);
    CHECK_EQ_INT(beeps(app.fault_since, 1000), 0);
    CHECK_EQ_INT(beeps(app.fault_since + FAULT_REPEAT_MS, 1000), 0);
}

static void test_the_bench_tier_still_sounds_when_silent(void){
    start();
    app.silent = 1;
    run(20, FLOOR, FLOOR);
    app_command(&app, 't', now_ms);
    app_command(&app, 't', now_ms);
    app_command(&app, 't', now_ms);
    CHECK_EQ_INT(app.test_tier, TIER_3);
    CHECK_EQ_INT(beeps(now_ms, 1000), 4);
    app_outputs(&app, now_ms + APP_TEST_TIER_MS);
    CHECK_EQ_INT(beeps(now_ms + APP_TEST_TIER_MS, 1000), 0);
}

static void test_dump_and_erase_are_left_to_the_caller(void){
    start();
    CHECK_EQ_INT(app_command(&app, 'd', 0), COMMAND_DUMP);
    const char *word = "ERASE";
    command_t last = COMMAND_NONE;
    for(int i = 0; word[i]; i++){
        last = app_command(&app, word[i], 0);
    }
    CHECK_EQ_INT(last, COMMAND_ERASE);
}

int main(void){
    test_the_start_is_logged();
    test_an_alert_drives_the_outputs_and_is_logged_once();
    test_a_dead_board_is_logged_and_chirps();
    test_a_threat_beep_wins_over_a_fault();
    test_a_lost_imu_is_reset_then_given_up();
    test_an_empty_window_does_not_count();
    test_full_records_are_kept_only_while_walking();
    test_sign_of_life_replaces_records();
    test_the_bench_tier_steps_round_and_ends();
    test_a_silent_alert_is_logged_but_not_sounded();
    test_a_silent_fault_is_logged_but_not_chirped();
    test_the_bench_tier_still_sounds_when_silent();
    test_dump_and_erase_are_left_to_the_caller();
    return harness_exit();
}
