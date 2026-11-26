#include "../harness.h"
#include "../rng.h"
#include "../../core/imu_health.h"

static imu_health_t health;
static int16_t tick;

static int good(void){
    imu_sample_t sample = { 0, 0, 4096, 0, 0, (int16_t)(++tick % 7) };
    return imu_health_update(&health, 1, &sample);
}

static int failed(void){
    imu_sample_t sample = { 0, 0, 0, 0, 0, 0 };
    return imu_health_update(&health, 0, &sample);
}

static int frozen(void){
    imu_sample_t sample = { 1, 2, 3, 4, 5, 6 };
    return imu_health_update(&health, 1, &sample);
}

static int feed(uint32_t n, int (*reading)(void)){
    int actions = 0;
    for(uint32_t i = 0; i < n; i++){
        actions |= reading();
    }
    return actions;
}

static void test_three_failures_in_a_row_start_a_reset(void){
    imu_health_init(&health);
    CHECK_EQ_INT(feed(IMU_FAIL_ERRORS - 1, failed), 0);
    CHECK_EQ_INT(health.state, IMU_STATE_OK);
    CHECK_EQ_INT(failed(), IMU_DO_RESET);
    CHECK_EQ_INT(health.state, IMU_STATE_RETRYING);
}

static void test_one_success_clears_the_count(void){
    imu_health_init(&health);
    for(int i = 0; i < 100; i++){
        feed(IMU_FAIL_ERRORS - 1, failed);
        good();
    }
    CHECK_EQ_INT(health.state, IMU_STATE_OK);
}

static void test_a_short_dropout_recovers_quietly(void){
    imu_health_init(&health);
    feed(100, failed); // 1 s
    CHECK_EQ_INT(feed(IMU_GOOD_SAMPLES, good), 0);
    CHECK_EQ_INT(health.state, IMU_STATE_OK);
}

static void test_it_is_given_up_after_exactly_5_s(void){
    imu_health_init(&health);
    feed(IMU_FAIL_ERRORS, failed);
    CHECK_EQ_INT(feed(IMU_GIVE_UP_SAMPLES - 1, failed) & IMU_NOW_LOST, 0);
    CHECK_EQ_INT(failed() & IMU_NOW_LOST, IMU_NOW_LOST);
    CHECK_EQ_INT(health.state, IMU_STATE_LOST);
    CHECK_EQ_INT(feed(1000, failed), IMU_DO_RESET); // keeps trying, reports once
    CHECK_EQ_INT(feed(IMU_GOOD_SAMPLES, good) & IMU_NOW_BACK, IMU_NOW_BACK);
    CHECK_EQ_INT(health.state, IMU_STATE_OK);
}

static void test_a_flapping_connection_is_still_given_up(void){
    imu_health_init(&health);
    int actions = feed(IMU_FAIL_ERRORS, failed);
    for(int i = 0; i < 100; i++){
        actions |= feed(IMU_GOOD_SAMPLES / 2, good);
        actions |= feed(2, failed);
    }
    CHECK(actions & IMU_NOW_LOST);
}

static void test_a_frozen_sensor_is_a_failure(void){
    imu_health_init(&health);
    CHECK_EQ_INT(feed(IMU_FROZEN_SAMPLES, frozen), 0);
    CHECK_EQ_INT(feed(IMU_FAIL_ERRORS, frozen), IMU_DO_RESET);
    CHECK(feed(IMU_GIVE_UP_SAMPLES, frozen) & IMU_NOW_LOST);
}

static void test_random_trouble_stays_legal(void){
    imu_health_init(&health);
    int lost = 0;
    for(int i = 0; i < 200000; i++){
        uint32_t kind = (rng() % 1000 < 3 || (i / 3000) % 3 == 1) ? rng() % 3 : 0;
        int action = kind == 0 ? good() : kind == 1 ? failed() : frozen();
        if(action & IMU_NOW_LOST){
            CHECK(!lost);
            lost = 1;
        }
        if(action & IMU_NOW_BACK){
            CHECK(lost);
            lost = 0;
        }
        CHECK_EQ_INT(lost, health.state == IMU_STATE_LOST);
    }
}

int main(void){
    test_three_failures_in_a_row_start_a_reset();
    test_one_success_clears_the_count();
    test_a_short_dropout_recovers_quietly();
    test_it_is_given_up_after_exactly_5_s();
    test_a_flapping_connection_is_still_given_up();
    test_a_frozen_sensor_is_a_failure();
    test_random_trouble_stays_legal();
    return harness_exit();
}
