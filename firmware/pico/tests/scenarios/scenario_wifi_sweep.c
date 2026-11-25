#include "../harness.h"
#include "../traffic.h"

#include <stdio.h>

#define CASES 100
#define WINDOWS_PER_CASE 300 // 30 s

int main(void){
    uint32_t control_alerts = 0;
    uint32_t gated_alerts = 0;

    for(uint32_t c = 0; c < CASES; c++){
        unsigned duty = 50 + rng() % 851; // 5% to 90%
        int level = -600 + (int)(rng() % 601); // -60 dBm to 0 dBm
        uint32_t fixed_on = (rng() % 2) ? 50 + rng() % 1201 : 0; // fixed or random packet lengths
        detect_t gated;
        detect_t control;
        traffic_t traffic = { 0, 0, 0 };
        int gated_alerted = 0;
        int control_alerted = 0;
        detect_init(&gated);
        detect_init(&control);

        for(uint32_t w = 0; w < WINDOWS_PER_CASE; w++){
            detect_window_t window = traffic_window(&traffic, duty, fixed_on, dbm10_to_counts(level), FLOOR_COUNTS, detect_duty_threshold(&gated.front), w * 100u);
            detect_window_t ungated = window;
            ungated.front_gap_permille = 0;
            ungated.back_gap_permille = 0;
            if(detect_step(&gated, &window) == DETECT_ALERT){
                gated_alerted = 1;
            }
            if(detect_step(&control, &ungated) == DETECT_ALERT){
                control_alerted = 1;
            }
        }
        gated_alerts += (uint32_t)gated_alerted;
        control_alerts += (uint32_t)control_alerted;
    }
    printf("sweep: %d cases, gated alerts %u, control (no gate) alerts %u\n", CASES, (unsigned)gated_alerts, (unsigned)control_alerts);
    CHECK_EQ_INT(gated_alerts, 0);
    CHECK(control_alerts >= 5); // the sweep really reaches the alert region without the gate
    return harness_exit();
}
