#include "../harness.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"

static void test_dbm_to_counts_round_trips(void){
    for(int32_t level = -747; level <= 321; level++){
        CHECK_EQ_INT(adc_to_dbm10(dbm10_to_adc(level)), level);
    }
}

static void test_dbm_to_counts_clamps(void){
    CHECK_EQ_INT(dbm10_to_adc(-747), 0);
    CHECK_EQ_INT(dbm10_to_adc(-1000), 0);
    CHECK_EQ_INT(dbm10_to_adc(1000), ADC_MAX_COUNTS);
    CHECK_EQ_INT(dbm10_to_adc(-300), 1714);
}

// feed enough windows of one level to finish the warm-up
static void start_in(detect_t *detect, uint16_t front, uint16_t back){
    detect_init(detect);
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = front, .back_mean = back };
    for(int i = 0; i < BASELINE_WARMUP_WINDOWS; i++){
        detect_step(detect, &window);
    }
}

static void test_fixed_value_until_the_baseline_is_ready(void){
    detect_t detect;
    detect_init(&detect);
    CHECK_EQ_INT(detect_duty_threshold(&detect.front), DUTY_THRESHOLD_COUNTS);
    CHECK_EQ_INT(detect_duty_threshold(&detect.back), DUTY_THRESHOLD_COUNTS);
}

static void test_threshold_follows_each_sectors_baseline(void){
    detect_t detect;
    start_in(&detect, 856, 950); // -52.4 and -49.9 dBm
    CHECK_EQ_INT(detect_duty_threshold(&detect.front), dbm10_to_adc(-524 + DUTY_MARGIN_DBM10));
    CHECK_EQ_INT(detect_duty_threshold(&detect.back), dbm10_to_adc(-499 + DUTY_MARGIN_DBM10));
}

static void test_threshold_never_exceeds_the_cap(void){
    detect_t detect;
    start_in(&detect, 1714, 4000); // strong sources present at power-on
    CHECK_EQ_INT(detect_duty_threshold(&detect.front), dbm10_to_adc(DUTY_THRESHOLD_MAX_DBM10));
    CHECK_EQ_INT(detect_duty_threshold(&detect.back), dbm10_to_adc(DUTY_THRESHOLD_MAX_DBM10));
}

static void test_threshold_stays_below_the_weakest_detectable_signal(void){
    for(uint16_t ambient = 800; ambient <= 1300; ambient += 10){
        detect_t detect;
        start_in(&detect, ambient, ambient);
        int32_t min_detect = baseline_dbm10(&detect.front.baseline) + MIN_DETECT_MARGIN_DBM10;
        CHECK(detect_duty_threshold(&detect.front) < dbm10_to_adc(min_detect));
    }
}

int main(void){
    test_dbm_to_counts_round_trips();
    test_dbm_to_counts_clamps();
    test_fixed_value_until_the_baseline_is_ready();
    test_threshold_follows_each_sectors_baseline();
    test_threshold_never_exceeds_the_cap();
    test_threshold_stays_below_the_weakest_detectable_signal();
    return harness_exit();
}
