#include "../harness.h"
#include "../../core/imu_feat.h"

#define ONE_G IMU_ONE_G_LSB
#define DEG_100_PER_S 3280
static const int32_t no_bias[3] = { 0, 0, 0 };
static imu_feat_t feat;

static void run(int16_t ax, int16_t az, int16_t gz, uint32_t n, int motor){
    imu_sample_t sample = { ax, 0, az, 0, 0, gz };
    for(uint32_t i = 0; i < n; i++){
        imu_feat_update(&feat, &sample, motor);
    }
}

static void step_once(uint32_t period_ms){
    run(0, ONE_G + 1500, 0, 10, 0);
    run(0, ONE_G, 0, period_ms / IMU_SAMPLE_MS - 10, 0);
}

static void test_exactly_45_degrees_is_a_turn(void){
    for(int sign = -1; sign <= 1; sign += 2){
        imu_feat_init(&feat, no_bias);
        run(0, ONE_G, 0, 1, 0);
        run(0, ONE_G, (int16_t)(sign * DEG_100_PER_S), 44, 0);
        CHECK(!imu_turned(&feat));
        run(0, ONE_G, (int16_t)(sign * DEG_100_PER_S), 1, 0);
        CHECK(imu_turned(&feat));
    }
}

static void test_a_turn_counts_for_exactly_2_s(void){
    imu_feat_init(&feat, no_bias);
    run(0, ONE_G, 0, 1, 0);
    run(0, ONE_G, DEG_100_PER_S, 45, 0);
    run(0, ONE_G, 0, 154, 0);
    CHECK(imu_turned(&feat));
    run(0, ONE_G, 0, 1, 0);
    CHECK(!imu_turned(&feat));
}

static void test_a_step_must_fall_back_before_the_next(void){
    imu_feat_init(&feat, no_bias);
    for(int i = 0; i < 8; i++){
        run(0, ONE_G + 800, 0, 10, 0);
        run(0, ONE_G + 300, 0, 40, 0);
    }
    CHECK(!imu_walking(&feat));
}

static void test_steps_more_than_1_s_apart_are_not_walking(void){
    imu_feat_init(&feat, no_bias);
    for(int i = 0; i < 8; i++){
        step_once(1500);
    }
    CHECK(!imu_walking(&feat));
}

static void test_steps_count_again_0_3_s_after_the_motor(void){
    imu_feat_init(&feat, no_bias);
    run(0, ONE_G, 0, 20, 1);
    run(0, ONE_G, 0, IMU_MOTOR_SETTLE_MS / IMU_SAMPLE_MS + 1, 0);
    for(int i = 0; i < IMU_WALK_STEPS; i++){
        step_once(500);
    }
    CHECK(imu_walking(&feat));
}

static int32_t sideways_after(int16_t ax){
    imu_feat_init(&feat, no_bias);
    run(0, ONE_G, 0, 1, 0);
    run(ax, 0, 0, 100, 0);
    return feat.gravity[0];
}

static void test_down_is_only_learned_near_1_g(void){
    CHECK(sideways_after(ONE_G * 9 / 10) > 0);
    CHECK_EQ_INT(sideways_after(ONE_G * 3 / 10), 0);
    CHECK_EQ_INT(sideways_after(ONE_G * 2), 0);
}

int main(void){
    test_exactly_45_degrees_is_a_turn();
    test_a_turn_counts_for_exactly_2_s();
    test_a_step_must_fall_back_before_the_next();
    test_steps_more_than_1_s_apart_are_not_walking();
    test_steps_count_again_0_3_s_after_the_motor();
    test_down_is_only_learned_near_1_g();
    return harness_exit();
}
