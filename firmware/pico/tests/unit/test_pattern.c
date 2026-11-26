#include "../harness.h"
#include "../../core/pattern.h"

static void count(alert_tier_t tier, int *motor_ms, int *beep_ms, int *beeps){
    int was = 0;
    *motor_ms = *beep_ms = *beeps = 0;
    for(uint32_t t = 0; t < 1000; t += 10){
        outputs_t out = pattern_alert(tier, t);
        *motor_ms += out.motor ? 10 : 0;
        *beep_ms += out.beeper ? 10 : 0;
        *beeps += out.beeper && !was;
        was = out.beeper;
    }
}

static void check(alert_tier_t tier, int motor_ms, int beep_ms, int beeps){
    int m, b, n;
    count(tier, &m, &b, &n);
    CHECK_EQ_INT(m, motor_ms);
    CHECK_EQ_INT(b, beep_ms);
    CHECK_EQ_INT(n, beeps);
}

static void test_fault_is_three_beeps_then_quiet_for_ten_minutes(void){
    int beeps = 0, was = 0;
    for(uint32_t t = 0; t < FAULT_REPEAT_MS; t += 10){
        int on = pattern_fault_beep(t);
        beeps += on && !was;
        was = on;
    }
    CHECK_EQ_INT(beeps, 3);
    CHECK_EQ_INT(pattern_fault_beep(FAULT_REPEAT_MS), 1);
}

int main(void){
    check(TIER_NONE, 0, 0, 0);
    check(TIER_1, 200, 0, 0);
    check(TIER_2, 1000, 100, 1);
    check(TIER_3, 1000, 400, 4);
    test_fault_is_three_beeps_then_quiet_for_ten_minutes();
    return harness_exit();
}