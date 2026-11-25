#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR 856
#define STRONG 1800 // above the alert level

static uint32_t first_alert(uint16_t start, uint16_t step, uint16_t gap, int front){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t w = 1; w <= 200; w++){
        int primed = w > 10;
        uint16_t level = primed ? (uint16_t)(start + step * (w - 11)) : FLOOR;
        uint16_t g = primed ? gap : 0;
        detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = front ? level : FLOOR, .back_mean = front ? FLOOR : level, .front_gap_permille = front ? g : 0, .back_gap_permille = front ? 0 : g };
        if(detect_step(&detect, &window) == DETECT_ALERT){
            return w;
        }
    }
    return 0;
}

static void test_the_strong_signal_rule_keeps_the_tight_gate(void){
    CHECK_EQ_INT(first_alert(STRONG, 0, GAP_MAX_PERMILLE, 1), 10 + CONFIRM_WINDOWS);
    CHECK_EQ_INT(first_alert(STRONG, 0, GAP_MAX_PERMILLE + 1, 1), 0);
    CHECK_EQ_INT(first_alert(STRONG, 0, GAP_MAX_RISING_PERMILLE, 1), 0);
    CHECK_EQ_INT(first_alert(STRONG, 0, GAP_MAX_PERMILLE + 1, 0), 0);
}

static void test_a_rising_signal_gets_the_loose_gate(void){
    uint32_t continuous = first_alert(FLOOR, 2, 0, 1);
    CHECK(continuous != 0);
    CHECK_EQ_INT(first_alert(FLOOR, 2, GAP_MAX_PERMILLE + 1, 1), continuous);
    CHECK_EQ_INT(first_alert(FLOOR, 2, GAP_MAX_RISING_PERMILLE, 1), continuous);
    CHECK_EQ_INT(first_alert(FLOOR, 2, GAP_MAX_RISING_PERMILLE, 0), continuous);
}

static void test_above_the_loose_gate_never_alerts(void){
    for(uint16_t gap = GAP_MAX_RISING_PERMILLE + 1; gap <= 1000; gap++){
        CHECK_EQ_INT(first_alert(FLOOR, 2, gap, 1), 0);
    }
    CHECK_EQ_INT(first_alert(FLOOR, 2, GAP_MAX_RISING_PERMILLE + 1, 0), 0);
}

int main(void){
    test_the_strong_signal_rule_keeps_the_tight_gate();
    test_a_rising_signal_gets_the_loose_gate();
    test_above_the_loose_gate_never_alerts();
    return harness_exit();
}