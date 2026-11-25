// US-4 and US-13: powering on next to a source must not make the duty gate hide it.
// Runs the whole path: samples, block_stats with the detector's own threshold, then detect_step.
#include "../harness.h"
#include "../traffic.h"

// one window of a continuous signal on the front sector
static detect_window_t continuous(detect_t *detect, int level_dbm10, uint32_t index){
    traffic_t traffic = { 0, 0, 0 };
    return traffic_window(&traffic, 500, 0, 0, dbm10_to_counts(level_dbm10), detect_duty_threshold(&detect->front), index * 100u);
}

// first window (1-based) that reaches ALERT, 0 = never
static uint32_t first_alert_at_power_on(int level_dbm10){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t w = 1; w <= 100; w++){
        detect_window_t window = continuous(&detect, level_dbm10, w - 1);
        if(detect_step(&detect, &window) == DETECT_ALERT){
            return w;
        }
    }
    return 0;
}

static void test_a_strong_source_at_power_on_still_alerts(void){
    CHECK_EQ_INT(first_alert_at_power_on(-290), CONFIRM_WINDOWS);
    CHECK_EQ_INT(first_alert_at_power_on(-200), CONFIRM_WINDOWS);
}

static void test_a_drone_over_a_moderate_source_still_alerts(void){
    detect_t detect;
    int alerted = 0;
    detect_init(&detect);

    for(uint32_t w = 0; w < 600; w++){ // 60 s next to a -40 dBm continuous source
        detect_window_t window = continuous(&detect, -400, w);
        CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
    }
    for(uint32_t w = 0; w < 150; w++){ // then something rises above it
        int level = -400 + (int)(2 * w); // 2 dB per second
        detect_window_t window = continuous(&detect, level, 600 + w);
        if(detect_step(&detect, &window) == DETECT_ALERT){
            alerted = 1;
        }
    }
    CHECK(alerted);
}

int main(void){
    test_a_strong_source_at_power_on_still_alerts();
    test_a_drone_over_a_moderate_source_still_alerts();
    return harness_exit();
}
