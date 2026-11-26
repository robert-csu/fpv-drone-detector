#include "../harness.h"
#include "../rng.h"
#include "../power.h"
#include "../../core/alert.h"
#include "../../core/calib.h"
#include "../../core/detect.h"

#include <math.h>
#include <stdio.h>

#define FLOOR_DBM (-52.4)

static detect_t detect;
static alert_t alert;

static void start(void){
    detect_init(&detect);
    alert_init(&alert);
}

static alert_tier_t step(double source_dbm){
    double level = add_dbm(FLOOR_DBM, source_dbm);
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = (uint16_t)((int)dbm10_to_adc((int)lround(level * 10.0)) + (int)(rng() % 5) - 2), .back_mean = 856 };
    int alerting = detect_step(&detect, &window) == DETECT_ALERT;
    return alert_step(&alert, alerting, detect.slope, detect.level);
}

static void test_camera_at_power_on(void){
    uint32_t buzzing = 0, loud = 0;
    start();
    for(int i = 0; i < 6000; i++){ // 10 minutes
        alert_tier_t tier = step(-20.0);
        buzzing += tier != TIER_NONE;
        loud += tier > TIER_1;
    }
    printf("camera at power-on: buzz %.1f s, beeping %.1f s in 10 minutes\n", buzzing / 10.0, loud / 10.0);
    CHECK_EQ_INT(loud, 0);
    CHECK_EQ_INT(buzzing, TIER_SHORT_WINDOWS - 1);
}

static void test_dive_then_hover(void){
    double first[4] = { 0, 0, 0, 0 };
    uint32_t buzz_while_hovering = 0;
    start();
    for(int i = 0; i < 600; i++){
        step(-90.0);
    }
    for(int w = 0; ; w++){
        double range = 3000.0 - 4.0 * w;
        if(range < 100.0){
            break;
        }
        alert_tier_t tier = step(-52.0 - 20.0 * log10(range / 800.0));
        if(first[tier] == 0){
            first[tier] = range / 40.0;
        }
    }
    printf("dive: first tier 2 %.1f s out, first tier 3 %.1f s out\n", first[TIER_2], first[TIER_3]);
    CHECK(first[TIER_2] >= 15.0);
    CHECK(first[TIER_3] >= 4.0);
    CHECK(first[TIER_2] > first[TIER_3]);
    for(int i = 0; i < 600; i++){
        buzz_while_hovering += step(-52.0 - 20.0 * log10(100.0 / 800.0)) != TIER_NONE;
    }
    printf("hovering at 100 m: buzz %.1f s of 60, then silent\n", buzz_while_hovering / 10.0);
    CHECK(buzz_while_hovering >= 250 && buzz_while_hovering <= 400);
}

int main(void){
    test_camera_at_power_on();
    test_dive_then_hover();
    return harness_exit();
}
