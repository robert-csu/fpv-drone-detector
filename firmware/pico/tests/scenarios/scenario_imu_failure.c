#include "../harness.h"
#include "../rng.h"
#include "../power.h"
#include "../../core/alert.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/fusion.h"
#include "../../core/imu_health.h"

#include <math.h>
#include <stdio.h>

typedef enum { WORKS, ABSENT_AT_BOOT, DIES_MID_DIVE, SHORT_DROPOUT, FROZEN, GARBAGE } fault_t;

static uint16_t reading(double dbm){
    return (uint16_t)((int)dbm10_to_adc((int)lround(add_dbm(-52.4, dbm) * 10.0)) + (int)(rng() % 5) - 2);
}

static double dive(fault_t fault){
    detect_t detect;
    alert_t alert;
    fusion_t fusion;
    imu_health_t health;
    detect_init(&detect);
    alert_init(&alert);
    fusion_init(&fusion);
    imu_health_init(&health);

    for(int w = 0; ; w++){
        double range = w < 600 ? 1e9 : 2000.0 - 4.0 * (w - 600);
        if(range < 20.0) return 0.0;
        int turned = 0;
        for(int s = 0; s < 10; s++){
            int t = w * 10 + s;
            imu_sample_t sample = { 0, 0, 4096, 0, 0, (int16_t)(rng() % 5) };
            int ok = 1;
            if(fault == ABSENT_AT_BOOT) ok = 0;
            if(fault == DIES_MID_DIVE && w > 650) ok = 0;
            if(fault == SHORT_DROPOUT && w > 650 && w < 670) ok = 0;
            if(fault == FROZEN) sample = (imu_sample_t){ 9, 9, 9, 9, 9, 9 };
            if(fault == GARBAGE){
                sample = (imu_sample_t){ (int16_t)rng(), (int16_t)rng(), (int16_t)rng(), (int16_t)rng(), (int16_t)rng(), (int16_t)rng() };
                turned |= rng() % 50 == 0 && t % 10 == 0;
            }
            int action = imu_health_update(&health, ok, &sample);
            if(action & IMU_NOW_LOST) detect_set_imu_lost(&detect, 1);
            if(action & IMU_NOW_BACK) detect_set_imu_lost(&detect, 0);
        }
        double p = range > 1e8 ? -90.0 : -52.0 - 20.0 * log10(range / 800.0);
        detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = reading(p), .back_mean = reading(p - 15) };
        int alerting = detect_step(&detect, &window) == DETECT_ALERT;
        alert_tier_t tier = alert_step(&alert, alerting, detect.slope, detect.level);
        if(health.state == IMU_STATE_OK){
            tier = fusion_step(&fusion, tier, detect.level, detect.slope, 0, turned);
        }
        if(tier >= TIER_2) return range / 40.0;
    }
}

int main(void){
    static const struct { const char *name; fault_t fault; double at_least; } cases[] = {
        { "IMU working", WORKS, 15.0 },
        { "no IMU at power-on", ABSENT_AT_BOOT, 10.0 },
        { "IMU dies during the dive", DIES_MID_DIVE, 10.0 },
        { "0.2 s dropout", SHORT_DROPOUT, 15.0 },
        { "frozen IMU", FROZEN, 10.0 },
        { "garbage values and false turns", GARBAGE, 3.0 },
    };
    for(size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); k++){
        double warning = dive(cases[k].fault);
        printf("IMU: %-34s dive first beep %5.1f s out\n", cases[k].name, warning);
        CHECK(warning >= cases[k].at_least);
    }
    return harness_exit();
}