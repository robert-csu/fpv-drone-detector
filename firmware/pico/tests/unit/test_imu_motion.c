#include "../harness.h"
#include "../../core/imu_feat.h"

#define ONE_G IMU_ONE_G_LSB
#define DPS(x) ((int16_t)((x) * IMU_GYRO_LSB_PER_DPS_X10 / 10))

static const int32_t no_bias[3] = { 0, 0, 0 };
static imu_feat_t feat;

static void run(int16_t gz, uint32_t n){
    imu_sample_t sample = { 0, 0, ONE_G, 0, 0, gz };
    for(uint32_t i = 0; i < n; i++){
        imu_feat_update(&feat, &sample, 0);
    }
}

static void test_turns(void){
    imu_feat_init(&feat, no_bias);
    run(DPS(100), 30); // 30 degrees
    CHECK(!imu_turned(&feat));
    run(DPS(100), 20); // 50 degrees in half a second
    CHECK(imu_turned(&feat));
    run(0, 200);
    CHECK(!imu_turned(&feat)); // 2 s later it no longer counts
    run(DPS(-100), 50); // the other way
    CHECK(imu_turned(&feat));
}

static void test_a_slow_turn_is_not_a_turn(void){
    imu_feat_init(&feat, no_bias);
    for(int i = 0; i < 40; i++){
        run(DPS(11), 10);
        CHECK(!imu_turned(&feat));
    }
}

int main(void){
    test_turns();
    test_a_slow_turn_is_not_a_turn();
    return harness_exit();
}
