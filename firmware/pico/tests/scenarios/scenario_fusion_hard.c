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
static int use_fusion = 1;

static uint16_t reading(double dbm){
    return (uint16_t)((int)dbm10_to_adc((int)lround(add_dbm(-52.4, dbm) * 10.0)) + (int)(rng() % 5) - 2);
}

static alert_tier_t step(double front_dbm, double back_dbm, int walking, int turned){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = reading(front_dbm), .back_mean = reading(back_dbm) };
    int alerting = detect_step(&detect, &window) == DETECT_ALERT;
    alert_tier_t tier = alert_step(&alert, alerting, detect.slope, detect.level);
    return use_fusion ? fusion_step(&fusion, tier, detect.level, detect.slope, walking, turned) : tier;
}

static void start(void){
    detect_init(&detect);
    alert_init(&alert);
    fusion_init(&fusion);
}

typedef struct { int walking, turned, behind; } motion_t;
typedef motion_t (*motion_fn)(double t, double to_go_s);

static motion_t stands(double t, double go){ (void)t; (void)go; return (motion_t){ 0, 0, 0 }; }
static motion_t walks(double t, double go){ (void)t; (void)go; return (motion_t){ 1, 0, 0 }; }
static motion_t looks_around(double t, double go){ (void)go; return (motion_t){ 0, fmod(t, 4.0) < 1.5, 0 }; }
static motion_t spins(double t, double go){ (void)t; (void)go; return (motion_t){ 0, 1, 0 }; }
static motion_t walks_and_looks(double t, double go){ (void)go; return (motion_t){ 1, fmod(t, 4.0) < 1.5, 0 }; }
static motion_t turns_and_flees(double t, double go){ (void)t; return (motion_t){ go < 11.0, go < 12.0 && go > 10.0, go < 11.0 }; }
static motion_t stops_walking_late(double t, double go){ (void)t; return (motion_t){ go > 8.0, 0, 0 }; }
static motion_t starts_walking_late(double t, double go){ (void)t; return (motion_t){ go < 8.0, 0, 0 }; }

typedef struct { double first_buzz, first_beep, beeping_at_3s; } heard_t;

static heard_t approach(motion_fn motion, double p800, double speed){
    heard_t heard = { 0, 0, 0 };
    start();
    for(int i = 0; i < 600; i++) step(-90, -90, motion(i * 0.1, 99).walking, motion(i * 0.1, 99).turned);
    for(int w = 0; ; w++){
        double range = 2000.0 - speed * 0.1 * w;
        if(range < 20.0) break;
        double go = range / speed;
        motion_t m = motion(60.0 + w * 0.1, go);
        double p = p800 - 20.0 * log10(range / 800.0);
        alert_tier_t tier = step(m.behind ? p - 15 : p, m.behind ? p : p - 15, m.walking, m.turned);
        if(tier != TIER_NONE && heard.first_buzz == 0) heard.first_buzz = go;
        if(tier >= TIER_2 && heard.first_beep == 0) heard.first_beep = go;
        if(go <= 3.0 && heard.beeping_at_3s == 0) heard.beeping_at_3s = tier >= TIER_2 ? 1 : -1;
    }
    return heard;
}

static const struct { const char *name; motion_fn motion; } MOTIONS[] = {
    { "standing", stands }, { "walking", walks }, { "looking around", looks_around },
    { "walking and looking", walks_and_looks }, { "spinning / stuck turn flag", spins },
    { "turns away and flees", turns_and_flees }, { "stops walking 8 s out", stops_walking_late },
    { "starts walking 8 s out", starts_walking_late },
};
static const struct { const char *name; double p800, speed; } DRONES[] = {
    { "500 mW 40 m/s", -52, 40 }, { "500 mW 20 m/s", -52, 20 }, { "10 dB stronger", -42, 40 }, { "10 dB weaker", -62, 40 },
};

static void test_drones_against_every_motion(void){
    printf("seconds before arrival: first buzz / first beep\n%-28s", "wearer");
    for(size_t d = 0; d < 4; d++) printf("%-17s", DRONES[d].name);
    printf("\n");
    for(size_t m = 0; m < sizeof(MOTIONS) / sizeof(MOTIONS[0]); m++){
        printf("%-28s", MOTIONS[m].name);
        for(size_t d = 0; d < 4; d++){
            heard_t h = approach(MOTIONS[m].motion, DRONES[d].p800, DRONES[d].speed);
            printf("%5.1f / %-9.1f", h.first_buzz, h.first_beep);
            CHECK(h.first_buzz >= 4.0);
            if(DRONES[d].p800 >= -52){
                CHECK(h.first_beep >= 3.0);
                CHECK(h.beeping_at_3s > 0);
            }
        }
        printf("\n");
    }
}

static double at(double ref, double distance){
    return ref - 20.0 * log10(distance / 5.0);
}

static void wander(double *beeping, double *buzzing){
    double x = 40.0, heading = -1.0;
    int walking = 0, side = 0;
    uint32_t left = 0, turning = 0;
    rng_state = 999;
    start();
    *beeping = *buzzing = 0;
    for(int i = 0; i < 18000; i++){
        if(left == 0){
            left = 50 + rng() % 200;
            walking = (int)(rng() % 2);
            if(rng() % 2){ heading = -heading; turning = 15; side = !side; }
        }
        left--;
        if(walking){ x += heading * 0.14; if(x < 8) x = 8; if(x > 60) x = 60; }
        double near = at(-30, x), far = at(-30, 70 - x);
        double front = side ? near : far - 3, back = side ? far - 3 : near;
        alert_tier_t tier = step(front, back - 8, walking, turning > 0);
        if(turning) turning--;
        *beeping += tier >= TIER_2 ? 0.1 : 0;
        *buzzing += tier == TIER_1 ? 0.1 : 0;
    }
}

static void test_half_an_hour_of_ordinary_life(void){
    double beeping, buzzing, plain_beeping, plain_buzzing;
    use_fusion = 0;
    wander(&plain_beeping, &plain_buzzing);
    use_fusion = 1;
    wander(&beeping, &buzzing);
    printf("\n30 min wandering between two cameras\n  without fusion: beeping %6.1f s, gentle buzz %6.1f s\n  with fusion:    beeping %6.1f s, gentle buzz %6.1f s\n", plain_beeping, plain_buzzing, beeping, buzzing);
    CHECK(beeping < plain_beeping / 2);
    CHECK(beeping + buzzing <= plain_beeping + plain_buzzing + 1.0);
}

static void test_a_second_drone_after_the_first(void){
    start();
    for(int i = 0; i < 600; i++) step(-90, -90, 0, 0);
    int beeped[2] = { 0, 0 };
    for(int drone = 0; drone < 2; drone++){
        for(double range = 2000.0; range > 20.0; range -= 4.0){
            double p = -52 - 20.0 * log10(range / 800.0);
            int turned = drone == 1 && range < 1200 && range > 1120;
            beeped[drone] |= step(p, p - 15, 0, turned) >= TIER_2;
        }
        for(int i = 0; i < 100; i++) step(-90, -90, 0, 0);
    }
    CHECK(beeped[0]);
    CHECK(beeped[1]);
}

int main(void){
    test_drones_against_every_motion();
    test_half_an_hour_of_ordinary_life();
    test_a_second_drone_after_the_first();
    return harness_exit();
}
