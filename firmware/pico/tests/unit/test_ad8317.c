#include "../harness.h"
#include "../../core/ad8317.h"
#include "../../core/calib.h"
#include "../../core/health.h"

static uint16_t raw_for_mv(uint32_t mv){
    return (uint16_t)((mv * ADC_MAX_COUNTS + 1650) / 3300);
}

static void test_known_points(void){
    CHECK_NEAR(adc_to_dbm10(ad8317_to_sensor_counts(raw_for_mv(400))), 0, 1);
    CHECK_NEAR(adc_to_dbm10(ad8317_to_sensor_counts(raw_for_mv(1060))), -300, 1);
    CHECK_NEAR(adc_to_dbm10(ad8317_to_sensor_counts(raw_for_mv(1600))), -545, 1);
}

static void test_stronger_signals_give_higher_counts(void){
    uint16_t last = ADC_MAX_COUNTS;
    for(uint32_t raw = raw_for_mv(AD8317_DEAD_MV) + 2u; raw <= (uint32_t)raw_for_mv(AD8317_STUCK_MV) - 2u; raw++){
        uint16_t now = ad8317_to_sensor_counts((uint16_t)raw);
        CHECK(now <= last);
        last = now;
    }
}

static void test_faults_are_judged_on_the_raw_voltage(void){
    CHECK_EQ_INT(health_classify(ad8317_to_sensor_counts(0), 0), HEALTH_LOW);
    CHECK_EQ_INT(health_classify(ad8317_to_sensor_counts(raw_for_mv(AD8317_DEAD_MV - 2)), 0), HEALTH_LOW);
    CHECK_EQ_INT(health_classify(ad8317_to_sensor_counts(raw_for_mv(AD8317_STUCK_MV + 2)), 0), HEALTH_RAILED);
    CHECK_EQ_INT(health_classify(ad8317_to_sensor_counts(ADC_MAX_COUNTS), 0), HEALTH_RAILED);
}

static void test_every_working_voltage_is_healthy(void){
    for(uint32_t mv = 300; mv <= 2400; mv += 10){
        CHECK_EQ_INT(health_classify(ad8317_to_sensor_counts(raw_for_mv(mv)), 0), HEALTH_OK);
    }
}

static void test_the_voltage_comes_back(void){
    CHECK_NEAR(ad8317_mv_from_counts(ad8317_to_sensor_counts(raw_for_mv(1060))), 1060, 3);
    CHECK_NEAR(ad8317_mv_from_counts(ad8317_to_sensor_counts(raw_for_mv(1600))), 1600, 3);
}

static void test_the_table_matches(void){
    static uint16_t table[ADC_MAX_COUNTS + 1];
    ad8317_build_table(table);
    uint16_t samples[4] = { 0, 1315, 4095, 60000 };
    ad8317_convert(table, samples, 4);
    CHECK_EQ_INT(samples[0], 0);
    CHECK_EQ_INT(samples[1], ad8317_to_sensor_counts(1315));
    CHECK_EQ_INT(samples[2], ADC_MAX_COUNTS);
    CHECK_EQ_INT(samples[3], ADC_MAX_COUNTS);
}

int main(void){
    test_known_points();
    test_stronger_signals_give_higher_counts();
    test_faults_are_judged_on_the_raw_voltage();
    test_every_working_voltage_is_healthy();
    test_the_voltage_comes_back();
    test_the_table_matches();
    return harness_exit();
}
