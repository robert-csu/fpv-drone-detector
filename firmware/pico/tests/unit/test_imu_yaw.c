#include "../harness.h"
#include "../../core/imu_feat.h"

#define ONE_G IMU_ONE_G_LSB
#define DPS(x) ((int16_t)((x) * IMU_GYRO_LSB_PER_DPS_X10 / 10))

static const int32_t no_bias[3] = { 0, 0, 0 };
static imu_feat_t feat;

static void run(imu_sample_t sample, uint32_t n){
    for(uint32_t i = 0; i < n; i++){
        imu_feat_update(&feat, &sample, 0);
    }
}

static void test_isqrt(void){
    CHECK_EQ_INT(imu_isqrt(0), 0);
    CHECK_EQ_INT(imu_isqrt(1), 1);
    CHECK_EQ_INT(imu_isqrt(15), 3);
    CHECK_EQ_INT(imu_isqrt(16), 4);
    CHECK_EQ_INT(imu_isqrt(4096u * 4096u), 4096);
    CHECK_EQ_INT(imu_isqrt(UINT32_MAX), 65535);
}

static void test_a_still_device_gives_its_bias(void){
    imu_cal_t cal;
    int32_t bias[3] = { 0, 0, 0 };
    imu_cal_init(&cal);
    imu_sample_t still = { 0, 0, ONE_G, 30, -20, 5 };
    for(int i = 0; i < IMU_CAL_SAMPLES - 1; i++){
        CHECK_EQ_INT(imu_cal_add(&cal, &still, bias), 0);
    }
    CHECK_EQ_INT(imu_cal_add(&cal, &still, bias), 1);
    CHECK_EQ_INT(bias[0], 30);
    CHECK_EQ_INT(bias[1], -20);
    CHECK_EQ_INT(bias[2], 5);
}

static void test_a_moving_device_is_rejected(void){
    imu_cal_t cal;
    int32_t bias[3];
    imu_cal_init(&cal);
    imu_sample_t a = { 0, 0, ONE_G, 0, 0, 0 };
    imu_sample_t b = { 0, 0, ONE_G, 0, 0, IMU_STILL_GYRO_LSB + 1 };
    CHECK_EQ_INT(imu_cal_add(&cal, &a, bias), 0);
    CHECK_EQ_INT(imu_cal_add(&cal, &b, bias), -1);
    CHECK_EQ_INT(cal.n, 0);
}

static void test_a_quarter_turn_is_measured(void){
    imu_feat_init(&feat, no_bias);
    run((imu_sample_t){ 0, 0, ONE_G, 0, 0, DPS(90) }, 100);
    CHECK_NEAR(feat.yaw_mdeg, 90000, 1800); // 2 %
}

static void test_any_way_up(void){
    imu_feat_init(&feat, no_bias);
    run((imu_sample_t){ ONE_G, 0, 0, DPS(90), 0, 0 }, 100);
    CHECK_NEAR(feat.yaw_mdeg, 90000, 1800);
    imu_feat_init(&feat, no_bias);
    run((imu_sample_t){ 0, 0, ONE_G, DPS(90), 0, 0 }, 100);
    CHECK_NEAR(feat.yaw_mdeg, 0, 100);
}

static void test_bias_is_removed(void){
    const int32_t bias[3] = { 0, 0, 200 };
    imu_feat_init(&feat, bias);
    run((imu_sample_t){ 0, 0, ONE_G, 0, 0, 200 }, 1000);
    CHECK_EQ_INT(feat.yaw_mdeg, 0);
}

static void test_full_scale_does_not_overflow(void){
    const int32_t bias[3] = { 100, 100, -100 };
    imu_feat_init(&feat, bias);
    run((imu_sample_t){ INT16_MAX, INT16_MAX, INT16_MAX, INT16_MIN, INT16_MIN, INT16_MIN }, 10);
    CHECK(feat.yaw_rate_mdps < -1500000);
    CHECK(feat.yaw_rate_mdps > -2000000);
}

int main(void){
    test_isqrt();
    test_a_still_device_gives_its_bias();
    test_a_moving_device_is_rejected();
    test_a_quarter_turn_is_measured();
    test_any_way_up();
    test_bias_is_removed();
    test_full_scale_does_not_overflow();
    return harness_exit();
}