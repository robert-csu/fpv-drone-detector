#include "../harness.h"
#include "../rng.h"
#include "../../core/imu_feat.h"

#include <math.h>
#include <stdio.h>

#define G 4096.0
#define PI 3.14159265358979

static imu_feat_t feat;
static const int32_t no_bias[3] = { 0, 0, 0 };
static double t_s;

typedef struct {
    uint32_t walking, turned, n;
} seen_t;

static int16_t clip(double v){
    v += (double)(rng() % 41) - 20.0; // sensor noise
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

static void sample(seen_t *seen, double ax, double ay, double az, double gx, double gy, double gz, int motor){
    imu_sample_t s = { clip(ax * G), clip(ay * G), clip(az * G), clip(gx * 32.8), clip(gy * 32.8), clip(gz * 32.8) };
    imu_feat_update(&feat, &s, motor);
    t_s += 0.01;
    seen->walking += (uint32_t)imu_walking(&feat);
    seen->turned += (uint32_t)imu_turned(&feat);
    seen->n++;
}

static void start(void){
    imu_feat_init(&feat, no_bias);
    t_s = 0.0;
}

static seen_t still(double seconds){
    seen_t seen = { 0, 0, 0 };
    for(int i = 0; i < (int)(seconds * 100); i++){
        sample(&seen, 0, 0, 1, 0, 0, 0, 0);
    }
    return seen;
}

static seen_t gait(double seconds, double cadence, double peak, double turn, double swing, int motor){
    seen_t seen = { 0, 0, 0 };
    for(int i = 0; i < (int)(seconds * 100); i++){
        double s = sin(2 * PI * cadence * t_s);
        double bounce = s > 0 ? peak * s * s : -0.4 * peak * s * s;
        sample(&seen, 0.1 * s, 0.05 * s, 1 + bounce, swing * s, 0, turn, motor);
    }
    return seen;
}

static seen_t drop(void){
    seen_t seen = { 0, 0, 0 };
    for(int i = 0; i < 45; i++){ // free fall of about 1 m, tumbling
        sample(&seen, 0.02, 0.01, 0.03, 300, 200, 150, 0);
    }
    for(int i = 0; i < 6; i++){ // impact and a bounce
        sample(&seen, 3, -2, i < 3 ? 7.5 : -1, 600, -500, 300, 0);
    }
    for(int i = 0; i < 300; i++){ // lands on its side and stays
        sample(&seen, 1, 0, 0, 0, 0, 0, 0);
    }
    return seen;
}

static seen_t vibration(double seconds, double hz, double peak){
    seen_t seen = { 0, 0, 0 };
    for(int i = 0; i < (int)(seconds * 100); i++){
        sample(&seen, 0, 0, 1 + peak * sin(2 * PI * hz * t_s), 0, 0, 0, 0);
    }
    return seen;
}

static void report(const char *name, seen_t s){
    printf("%-40s walking %3.0f%%  turned %3.0f%%  yaw %6.0f deg\n", name, 100.0 * s.walking / s.n, 100.0 * s.turned / s.n, feat.yaw_mdeg / 1000.0);
}

int main(void){
    seen_t s;

    start();
    s = gait(20, 1.8, 0.35, 0, 20, 0);
    report("walking 20 s", s);
    CHECK(s.walking * 100 > s.n * 85);
    CHECK_EQ_INT(s.turned, 0);

    start();
    s = gait(10, 3.0, 1.8, 0, 60, 0);
    report("sprinting 10 s", s);
    CHECK(s.walking * 100 > s.n * 80);
    CHECK_EQ_INT(s.turned, 0);

    start();
    still(2);
    gait(0.9, 1.8, 0.35, 200, 20, 0);
    s = gait(10, 3.0, 1.8, 0, 60, 0);
    report("turn 180 then sprint away", s);
    CHECK(s.walking * 100 > s.n * 80);
    CHECK_NEAR(feat.yaw_mdeg, 180000, 15000);

    start();
    s = gait(20, 1.8, 0.35, 9, 25, 0);
    report("walking a long curve, 9 deg/s", s);
    CHECK_EQ_INT(s.turned, 0);

    start();
    s = gait(20, 1.8, 0.3, 0, 90, 0);
    report("walking, device swinging in a pocket", s);
    CHECK_EQ_INT(s.turned, 0);

    start();
    still(2);
    s = drop();
    report("dropped 1 m, lands on its side", s);
    CHECK_EQ_INT(s.walking, 0);
    int32_t after_drop = feat.yaw_mdeg;
    s = still(10);
    report("  then lying still 10 s", s);
    CHECK_EQ_INT(s.walking, 0);
    CHECK_EQ_INT(s.turned, 0);
    CHECK_NEAR(feat.yaw_mdeg, after_drop, 3000);

    start();
    s = (seen_t){ 0, 0, 0 };
    for(int i = 0; i < 20; i++){
        for(int k = 0; k < 6; k++) sample(&s, 0, 0, 1.5, 0, 0, 0, 0);
        for(int k = 0; k < 4; k++) sample(&s, 0, 0, 1.0, 0, 0, 0, 0);
        for(int k = 0; k < 6; k++) sample(&s, 0, 0, 1.4, 0, 0, 0, 0);
        for(int k = 0; k < 39; k++) sample(&s, 0, 0, 0.9, 0, 0, 0, 0);
    }
    report("walking with heel-and-toe double peaks", s);
    CHECK(s.walking * 100 > s.n * 80);

    start();
    gait(10, 1.8, 0.35, 0, 20, 0);
    vibration(10, 12.0, 0.4);
    s = vibration(5, 12.0, 0.4);
    report("walk, then ride (last 5 s)", s);
    CHECK_EQ_INT(s.walking, 0);

    start();
    s = vibration(20, 12.0, 0.4);
    report("vehicle or machine vibration, 12 Hz", s);
    CHECK_EQ_INT(s.walking, 0);

    start();
    s = vibration(20, 6.0, 0.5);
    report("rough ride, 6 Hz", s);
    CHECK_EQ_INT(s.walking, 0);

    start();
    still(2);
    s = (seen_t){ 0, 0, 0 };
    for(int i = 0; i < 3; i++){
        for(int k = 0; k < 30; k++) sample(&s, 0, 0, 0.1, 0, 0, 0, 0);
        for(int k = 0; k < 8; k++) sample(&s, 0, 0, 3.5, 0, 0, 0, 0);
        for(int k = 0; k < 200; k++) sample(&s, 0, 0, 1, 0, 0, 0, 0);
    }
    report("three jumps, 2 s apart", s);
    CHECK_EQ_INT(s.walking, 0);

    start();
    gait(5, 1.8, 0.35, 0, 0, 0);
    s = gait(20, 1.8, 0.35, 0, 0, 1);
    report("walking while the motor buzzes", s);
    CHECK(s.walking * 100 > s.n * 85);
    still(3);
    CHECK(imu_walking(&feat) == 0);

    start();
    s = (seen_t){ 0, 0, 0 };
    for(int i = 0; i < 1000; i++){
        double a = 0.6 * sin(2 * PI * 0.25 * t_s);
        sample(&s, sin(a), 0, cos(a), 0, 54 * cos(2 * PI * 0.25 * t_s), 0, 0);
    }
    report("slow tilting, no turn", s);
    CHECK_EQ_INT(s.walking, 0);
    CHECK_EQ_INT(s.turned, 0);

    return harness_exit();
}
