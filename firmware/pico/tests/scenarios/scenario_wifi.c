#include "../harness.h"
#include "../traffic.h"

#include <math.h>
#include <stdio.h>

#define DURATION_WINDOWS 3000 // 5 minutes per case

typedef struct {
    uint32_t gated_alert; // window index (1-based) of the first ALERT, 0 = never
    uint32_t control_alert;
} outcome_t;

static void feed_both(detect_t *gated, detect_t *control, const detect_window_t *window, uint32_t index, outcome_t *outcome){
    detect_window_t ungated = *window;
    ungated.front_gap_permille = 0;
    ungated.back_gap_permille = 0;
    if(detect_step(gated, window) == DETECT_ALERT && outcome->gated_alert == 0){
        outcome->gated_alert = index;
    }
    if(detect_step(control, &ungated) == DETECT_ALERT && outcome->control_alert == 0){
        outcome->control_alert = index;
    }
}

// constant duty and level for n_windows
static outcome_t run_steady(unsigned duty_permille, uint32_t fixed_on, int level_dbm10, uint32_t n_windows){
    detect_t gated, control;
    traffic_t traffic = { 0, 0, 0 };
    outcome_t outcome = { 0, 0 };
    detect_init(&gated);
    detect_init(&control);

    for(uint32_t w = 1; w <= n_windows; w++){
        detect_window_t window = traffic_window(&traffic, duty_permille, fixed_on, dbm10_to_counts(level_dbm10), FLOOR_COUNTS, detect_duty_threshold(&gated.front), (w - 1) * 100u);
        feed_both(&gated, &control, &window, w, &outcome);
    }
    return outcome;
}

static void report(const char *name, outcome_t o){
    printf("%-34s gated: %-8s control (no gate): %s\n", name, o.gated_alert ? "ALERT" : "never", o.control_alert ? "ALERT" : "never");
}

static void test_steady_traffic(void){
    static const struct { const char *name; unsigned duty; uint32_t fixed_on; int level; int control_alerts; int recorded_only; } cases[] = {
        // name                       duty  on  level  control must alert, recorded only
        { "S2.1  5% duty, -45 dBm",     50,  0,  -450, 0, 0 },
        { "S2.1 20% duty, -45 dBm",    200,  0,  -450, 0, 0 },
        { "S2.1 50% duty, -45 dBm",    500,  0,  -450, 0, 0 },
        { "S2.1 90% duty, -45 dBm",    900,  0,  -450, 0, 0 },
        { "S2.2  5% duty, -10 dBm",     50,  0,  -100, 0, 0 },
        { "S2.2 20% duty, -10 dBm",    200,  0,  -100, 0, 0 },
        { "S2.2 50% duty, -10 dBm",    500,  0,  -100, 0, 0 },
        { "S2.8 60% duty, -10 dBm",    600,  0,  -100, 1, 0 },
        { "S2.2 90% duty, -10 dBm",    900,  0,  -100, 1, 0 },
        { "S2.3 beacons, -45 dBm",       3, 75,  -450, 0, 0 },
        { "limit: 97% duty, -10 dBm",  970,  0,  -100, 1, 1 },
    };

    for(size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); k++){
        outcome_t o = run_steady(cases[k].duty, cases[k].fixed_on, cases[k].level, DURATION_WINDOWS);
        report(cases[k].name, o);
        if(!cases[k].recorded_only){
            CHECK_EQ_INT(o.gated_alert, 0); // the gate stops all of it
        }
        if(cases[k].control_alerts && !cases[k].recorded_only){
            CHECK(o.control_alert != 0); // and without the gate these would alert
        }
    }
}

// bursty traffic like walking towards router
static void test_rising_bursty_traffic(void){
    detect_t gated, control;
    traffic_t traffic = { 0, 0, 0 };
    outcome_t outcome = { 0, 0 };
    detect_init(&gated);
    detect_init(&control);

    for(uint32_t w = 1; w <= 300; w++){
        uint32_t ramp = w < 200 ? w : 200;
        int level = -450 + (int)(200 * ramp / 200); // -45 dBm up to -25 dBm
        detect_window_t window = traffic_window(&traffic, 500, 0, dbm10_to_counts(level), FLOOR_COUNTS, detect_duty_threshold(&gated.front), (w - 1) * 100u);
        feed_both(&gated, &control, &window, w, &outcome);
    }
    report("S2.4 rising bursty, 50% duty", outcome);
    CHECK_EQ_INT(outcome.gated_alert, 0);
    CHECK(outcome.control_alert != 0);
}

static void test_step_to_moderate_level(void){
    detect_t detect;
    uint32_t first_alert = 0;
    const uint32_t step_at = 61;
    detect_init(&detect);

    for(uint32_t w = 1; w <= 200; w++){
        detect_window_t window = { .t_ms = (w - 1) * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = w < step_at ? FLOOR_COUNTS : dbm10_to_counts(-460), .back_mean = FLOOR_COUNTS };
        if(detect_step(&detect, &window) == DETECT_ALERT && first_alert == 0){
            first_alert = w;
        }
    }
    printf("%-34s first ALERT at window %u (step at %u): continuous, so the gate cannot help\n", "S2.7 step to -46 dBm", (unsigned)first_alert, (unsigned)step_at);
    CHECK(first_alert > step_at && first_alert < step_at + 50);
}

// Wi-Fi bursts over a weak rising continuous carrier (a diving 500 mW drone)
static void test_bursts_over_a_dive(void){
    detect_t gated, control;
    traffic_t traffic = { 0, 0, 0 };
    outcome_t outcome = { 0, 0 };
    detect_init(&gated);
    detect_init(&control);

    for(uint32_t w = 1; w <= 800; w++){
        double range = 1500.0 - 40.0 * (double)(w - 1) * 0.1;
        if(range < 5.0) break;
        double level = -52.0 - 20.0 * log10(range / 800.0);
        uint16_t carrier = dbm10_to_counts((int)(level * 10.0));
        if(carrier < FLOOR_COUNTS) carrier = FLOOR_COUNTS;
        detect_window_t window = traffic_window(&traffic, 500, 0, dbm10_to_counts(-450), carrier, detect_duty_threshold(&gated.front), (w - 1) * 100u);
        feed_both(&gated, &control, &window, w, &outcome);
    }
    double gated_range = outcome.gated_alert ? 1500.0 - 4.0 * (double)(outcome.gated_alert - 1) : 0.0;
    printf("%-34s gated alert at window %u (%.0f m, %.1f s warning); control at window %u\n", "S2.6 bursts over a 500 mW dive", (unsigned)outcome.gated_alert, gated_range, gated_range / 40.0, (unsigned)outcome.control_alert);
    CHECK(outcome.gated_alert != 0); // the dive is still detected through the Wi-Fi
    CHECK(gated_range / 40.0 >= 7.0);
}

int main(void){
    test_steady_traffic();
    test_rising_bursty_traffic();
    test_step_to_moderate_level();
    test_bursts_over_a_dive();
    return harness_exit();
}
