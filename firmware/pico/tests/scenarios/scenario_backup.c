#include "../harness.h"
#include "../rng.h"
#include "../../core/ad8317.h"
#include "../../core/app.h"
#include "../../core/window.h"

#include <string.h>

static app_t app;
static window_builder_t builder;
static uint16_t table[ADC_MAX_COUNTS + 1];
static uint16_t front[BLOCK_SAMPLES], back[BLOCK_SAMPLES];
static char last_line[160];
static uint32_t faults_back, now_ms;

static void print(void *context, const char *line){
    (void)context;
    strncpy(last_line, line, sizeof(last_line) - 1);
    faults_back += strstr(line, "rf-back") != NULL;
}

static void store(void *context, log_area_id_t area, const uint8_t slot[LOG_SLOT_SIZE]){
    (void)context;
    (void)area;
    (void)slot;
}

static void start(void){
    app_hooks_t hooks = { print, store, NULL };
    app_init(&app, hooks, BOOT_POWER_ON, 1);
    app.backup = 1;
    window_builder_init(&builder);
    ad8317_build_table(table);
    faults_back = 0;
    now_ms = 0;
}

static uint16_t raw_for_mv(double mv){
    return (uint16_t)(mv * 4095.0 / 3300.0 + 0.5);
}

static alert_tier_t window_of(double signal_mv, unsigned on_percent){
    log_status_t counters = { 0, 0, 0, 0, 0 };
    for(int b = 0; b < WINDOW_BLOCKS; b++){
        for(size_t i = 0; i < BLOCK_SAMPLES; i++){
            double mv = (i % 250) < 250u * on_percent / 100u ? signal_mv : 1700.0;
            front[i] = signal_mv <= 0 ? 0 : (uint16_t)(raw_for_mv(mv) + (rng() % 5) - 2);
        }
        ad8317_convert(table, front, BLOCK_SAMPLES);
        memset(back, 0, sizeof(back));
        detect_window_t window;
        now_ms += 10;
        if(window_builder_add(&builder, front, back, detect_duty_threshold(&app.detect.front), detect_duty_threshold(&app.detect.back), now_ms, &window)){
            app_window(&app, &window, &counters);
        }
    }
    return app.tier;
}

static void test_quiet_stays_quiet_and_the_missing_back_is_no_fault(void){
    start();
    for(int i = 0; i < 600; i++){
        CHECK_EQ_INT(window_of(1700.0, 100), TIER_NONE);
    }
    CHECK_EQ_INT(faults_back, 0);
    CHECK(!app.faulty);
}

static void test_an_approaching_transmitter_alerts(void){
    start();
    for(int i = 0; i < 100; i++){
        window_of(1700.0, 100);
    }
    alert_tier_t highest = TIER_NONE;
    for(int i = 0; i < 150; i++){
        alert_tier_t tier = window_of(1650.0 - 6.0 * i, 100);
        highest = tier > highest ? tier : highest;
    }
    printf("backup: approaching transmitter reaches tier %d\n", (int)highest);
    CHECK(highest >= TIER_2);
}

static void test_bursty_traffic_does_not_alert(void){
    start();
    for(int i = 0; i < 100; i++){
        window_of(1700.0, 100);
    }
    for(int i = 0; i < 300; i++){
        CHECK_EQ_INT(window_of(900.0, 40), TIER_NONE);
    }
}

static void test_an_unplugged_module_is_a_fault_not_a_signal(void){
    start();
    for(int i = 0; i < 100; i++){
        window_of(1700.0, 100);
    }
    for(int i = 0; i < 100; i++){
        CHECK_EQ_INT(window_of(0.0, 100), TIER_NONE);
    }
    CHECK_EQ_INT(app.detect.state, DETECT_DEGRADED);
    CHECK(app.faulty);
}

static void test_sign_of_life_shows_the_module_voltage(void){
    start();
    app_command(&app, 'm', 0);
    for(int i = 0; i < 21; i++){
        window_of(1600.0, 100);
    }
    printf("%s\n", last_line);
    CHECK(strstr(last_line, "# front 1.") != NULL);
    CHECK(strstr(last_line, " -54.") != NULL);
}

int main(void){
    test_quiet_stays_quiet_and_the_missing_back_is_no_fault();
    test_an_approaching_transmitter_alerts();
    test_bursty_traffic_does_not_alert();
    test_an_unplugged_module_is_a_fault_not_a_signal();
    test_sign_of_life_shows_the_module_voltage();
    return harness_exit();
}
