#include "../harness.h"
#include "../rng.h"
#include "../power.h"
#include "../../core/alert.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/fusion.h"

#include <math.h>
#include <stdio.h>

static detect_t detect;
static alert_t alert;
static fusion_t fusion;
static int use_fusion;
static double buzz_s, beep_s;

static uint16_t reading(double dbm){
    return (uint16_t)((int)dbm10_to_adc((int)lround(add_dbm(-52.4, dbm) * 10.0)) + (int)(rng() % 5) - 2);
}

static alert_tier_t step(double front_dbm, double back_dbm, int walking, int turned){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = reading(front_dbm), .back_mean = reading(back_dbm) };
    int alerting = detect_step(&detect, &window) == DETECT_ALERT;
    alert_tier_t tier = alert_step(&alert, alerting, detect.slope, detect.level);
    if(use_fusion){
        tier = fusion_step(&fusion, tier, detect.level, detect.slope, walking, turned);
    }
    buzz_s += tier == TIER_1 ? 0.1 : 0.0;
    beep_s += tier >= TIER_2 ? 0.1 : 0.0;
    return tier;
}

static void start(int fused){
    detect_init(&detect);
    alert_init(&alert);
    fusion_init(&fusion);
    use_fusion = fused;
    buzz_s = beep_s = 0.0;
}

static double at(double ref, double distance){
    return ref - 20.0 * log10(distance / 5.0);
}

static void turning_near_a_camera(void){
    for(int i = 0; i < 6000; i++){
        int phase = i % 200;
        int side = (i / 200) % 2;
        double k = phase < 9 ? phase / 9.0 : 1.0;
        double to_front = side ? k : 1.0 - k;
        double front = i < 200 ? at(-30, 12) : at(-45, 12) + 15.0 * to_front;
        double back = i < 200 ? at(-45, 12) : at(-30, 12) - 15.0 * to_front;
        step(front, back, 0, i >= 200 && phase < 20);
    }
}

static void walking_up_to_a_camera(void){
    for(int i = 0; i < 100; i++) step(-90, -90, 0, 0);
    for(int i = 0; i < 660; i++){
        double d = 100.0 - 0.14 * i;
        step(at(-30, d), at(-45, d), 1, 0);
    }
}

static void turn_and_sprint_from_a_source(void){
    for(int i = 0; i < 600; i++) step(at(-30, 12), at(-45, 12), 0, 0);
    buzz_s = beep_s = 0.0;
    for(int i = 0; i < 9; i++){ double k = i / 9.0; step(at(-30, 12) - 15 * k, at(-45, 12) + 15 * k, 0, 1); }
    for(int i = 0; i < 100; i++){ double d = 12 + 0.6 * i; step(at(-45, d), at(-30, d), i > 15, i < 15); }
}

static double dive(int walking, int turn_first){
    double first = 0.0;
    for(int i = 0; i < 600; i++) step(-90, -90, walking, 0);
    for(int w = 0; ; w++){
        double range = 2000.0 - 4.0 * w;
        if(range < 20.0) break;
        double p = -52.0 - 20.0 * log10(range / 800.0);
        int turned = turn_first && range < 900.0 && range > 820.0;
        if(step(p, p - 15, walking, turned) >= TIER_2 && first == 0.0) first = range / 40.0;
    }
    return first;
}

static void ambient(const char *name, void (*run)(void)){
    start(0);
    run();
    double plain = beep_s;
    start(1);
    run();
    printf("%-36s beeping %6.1f s without fusion, %5.1f s with (gentle buzz %5.1f s)\n", name, plain, beep_s, buzz_s);
    CHECK(beep_s < 1.0);
}

static void drone(const char *name, int walking, int turn_first, double at_least){
    start(0);
    double plain = dive(walking, turn_first);
    start(1);
    double fused = dive(walking, turn_first);
    printf("%-36s first beep %5.1f s out without fusion, %5.1f s with\n", name, plain, fused);
    CHECK(fused >= at_least);
}

int main(void){
    ambient("turning near a camera, 10 min", turning_near_a_camera);
    ambient("walking up to a camera", walking_up_to_a_camera);
    ambient("turn and sprint from a source", turn_and_sprint_from_a_source);
    drone("dive while standing still", 0, 0, 15.0);
    drone("dive while walking", 1, 0, 2.0);
    drone("dive just after a turn", 0, 1, 10.0);
    return harness_exit();
}