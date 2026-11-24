#include "../harness.h"
#include "../../core/config.h"
#include "../../core/calib.h"

static void test_datasheet_points(void){
    CHECK_EQ_INT(adc_to_dbm10(856), -524); // 0.69 V idle floor
    CHECK_EQ_INT(adc_to_dbm10(2234), -164); // 1.80 V
    CHECK_EQ_INT(adc_to_dbm10(1714), -300); // -30 dBm, the alert level
}

static void test_zero_counts(void){
    CHECK_EQ_INT(adc_to_dbm10(0), CAL_DBM10_OFFSET);
}

static void test_full_scale(void){
    CHECK_EQ_INT(adc_to_dbm10(4095), 321);
}

static void test_clamping(void){
    int32_t full = adc_to_dbm10(ADC_MAX_COUNTS);
    CHECK_EQ_INT(adc_to_dbm10(4096), full);
    CHECK_EQ_INT(adc_to_dbm10(5000), full);
    CHECK_EQ_INT(adc_to_dbm10(0xFFFF), full); // raw sample with error flag set
}

static void test_monotonic(void){
    for(uint32_t c = 1; c <= ADC_MAX_COUNTS; c++){
        CHECK(adc_to_dbm10(c) >= adc_to_dbm10(c - 1));
    }
}

int main(void){
    test_datasheet_points();
    test_zero_counts();
    test_full_scale();
    test_clamping();
    test_monotonic();
    return harness_exit();
}