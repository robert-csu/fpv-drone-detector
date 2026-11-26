#include "../harness.h"
#include "../rng.h"
#include "../power.h"
#include "../../core/alert.h"
#include "../../core/calib.h"
#include "../../core/detect.h"

#include <math.h>
#include <stdio.h>

static detect_t detect;
static alert_t alert;
static double buzz_s, beep_s;

static uint16_t reading(double dbm){
    return (uint16_t)((int)dbm10_to_adc((int)lround(add_dbm(-52.4, dbm) * 10.0)) + (int)(rng() % 5) - 2);
}

static alert_tier_t step(double front_dbm, double back_dbm){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = reading(front_dbm), .back_mean = reading(back_dbm) };
    int alerting = detect_step(&detect, &window) == DETECT_ALERT;
    alert_tier_t tier = alert_step(&alert, alerting, detect.slope, detect.level);
    buzz_s += tier == TIER_1 ? 0.1 : 0.0;
    beep_s += tier >= TIER_2 ? 0.1 : 0.0;
    return tier;
}

static void start(void){
    detect_init(&detect);
    alert_init(&alert);
}

static void count_from_here(void){
    buzz_s = beep_s = 0.0;
}

static void report(const char *name){
    printf("%-52s gentle %5.1f s, beeping %5.1f s\n", name, buzz_s, beep_s);
}

static double at(double ref, double distance){
    return ref - 20.0 * log10(distance / 5.0);
}

int main(void){
    // sprint straight away from a source that stays in front (a patch antenna hears 15 dB less behind)
    start();
    for(int i = 0; i < 300; i++) step(at(-30, 8), at(-45, 8));
    count_from_here();
    for(int i = 0; i < 100; i++){ double d = 8 + 0.6 * i; step(at(-30, d), at(-45, d)); }
    report("backing away at 6 m/s, source in front");
    CHECK_EQ_INT((int)beep_s, 0);

    // turn around and sprint: the source swings from front to back
    start();
    for(int i = 0; i < 600; i++) step(at(-30, 12), at(-45, 12));
    count_from_here();
    for(int i = 0; i < 9; i++){ double k = i / 9.0; step(at(-30, 12) - 15 * k, at(-45, 12) + 15 * k); }
    for(int i = 0; i < 100; i++){ double d = 12 + 0.6 * i; step(at(-45, d), at(-30, d)); }
    report("turn around and sprint from a source (known)");

    // sprinting away does not outrun a drone: it must still alert
    start();
    for(int i = 0; i < 600; i++) step(-90, -90);
    count_from_here();
    double first = 0.0;
    for(int w = 0; ; w++){
        double range = 2000.0 - (40.0 - 6.0) * 0.1 * w;
        if(range < 20.0) break;
        double p = -52.0 - 20.0 * log10(range / 800.0);
        if(step(p - 15, p) >= TIER_2 && first == 0.0) first = range / 34.0;
    }
    printf("%-52s first beep %5.1f s before it arrives\n", "sprinting away from a diving drone", first);
    CHECK(first >= 10.0);

    // dropping the device: antennas face the ground for 3 s, then it is picked up
    start();
    for(int i = 0; i < 600; i++) step(at(-30, 12), at(-45, 12));
    count_from_here();
    for(int i = 0; i < 30; i++) step(-60, -60);
    for(int i = 0; i < 200; i++) step(at(-30, 12), at(-45, 12));
    report("dropped near a source, picked up 3 s later (known)");

    // ducking behind a wall and standing up again, three times
    start();
    for(int i = 0; i < 600; i++) step(at(-30, 15), at(-45, 15));
    count_from_here();
    for(int k = 0; k < 3; k++){
        for(int i = 0; i < 40; i++) step(at(-30, 15) - 20, at(-45, 15) - 20);
        for(int i = 0; i < 60; i++) step(at(-30, 15), at(-45, 15));
    }
    report("ducking behind cover three times (known)");
    return harness_exit();
}
