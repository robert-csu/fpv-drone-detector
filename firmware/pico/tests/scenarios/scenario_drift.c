#include "../harness.h"
#include "../rng.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"
#include "../power.h"

#include <math.h>
#include <stdio.h>

#define FLOOR_DBM10 (-524)
#define DRIFT_WINDOWS 18000u // 30 minutes

typedef struct {
    int front_offset; // board error in deci-dB, added to everything that sector reads
    int back_offset;
    int floor_rise; // noise floor change only, deci-dB
} setup_t;

static uint16_t reading(double signal_dbm, int offset, int floor_rise){
    int level = FLOOR_DBM10 + floor_rise;
    level = (int)lround(add_dbm(level / 10.0, signal_dbm) * 10.0);
    return (uint16_t)((int)dbm10_to_adc(level + offset) + (int)(rng() % 5) - 2);
}

static detect_state_t step(detect_t *detect, double front_dbm, double back_dbm, setup_t setup, uint32_t index){
    detect_window_t window = { .t_ms = index * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = reading(front_dbm, setup.front_offset, setup.floor_rise), .back_mean = reading(back_dbm, setup.back_offset, setup.floor_rise) };
    return detect_step(detect, &window);
}

static double run(setup_t target, int front_sees, int back_sees, uint32_t *false_windows){
    detect_t detect;
    uint32_t index = 0;
    detect_init(&detect);
    *false_windows = 0;

    for(uint32_t i = 0; i < DRIFT_WINDOWS; i++){
        setup_t now = { target.front_offset * (int)i / (int)(DRIFT_WINDOWS - 1),
                        target.back_offset * (int)i / (int)(DRIFT_WINDOWS - 1),
                        target.floor_rise * (int)i / (int)(DRIFT_WINDOWS - 1) };
        if(step(&detect, -90.0, -90.0, now, index++) != DETECT_IDLE){
            (*false_windows)++;
        }
    }
    for(uint32_t i = 0; ; i++){
        double range = 3000.0 - 4.0 * (double)i; // 40 m/s
        if(range < 5.0){
            return 0.0;
        }
        double drone = -52.0 - 20.0 * log10(range / 800.0);
        if(step(&detect, front_sees ? drone : -90.0, back_sees ? drone : -90.0, target, index++) == DETECT_ALERT){
            return range / 40.0;
        }
    }
}

static double check_case(const char *name, setup_t setup, int front_sees, int back_sees, double reference){
    uint32_t false_windows = 0;
    double warning = run(setup, front_sees, back_sees, &false_windows);
    printf("%-34s warning %5.1f s, non-idle windows while quiet: %u\n", name, warning, (unsigned)false_windows);
    CHECK_EQ_INT(false_windows, 0);
    if(reference > 0.0){
        CHECK(fabs(warning - reference) <= 1.0);
    }
    return warning;
}

int main(void){
    setup_t none = { 0, 0, 0 };
    double reference = check_case("no drift", none, 1, 1, 0.0);
    CHECK(reference >= 10.0);

    check_case("R1 both boards drift +5 dB", (setup_t){ 50, 50, 0 }, 1, 1, reference);
    check_case("R1 both boards drift -5 dB", (setup_t){ -50, -50, 0 }, 1, 1, reference);

    double one_sector = check_case("no drift, one sector", none, 1, 0, 0.0);

    check_case("R2 back +6 dB, dive on front", (setup_t){ 0, 60, 0 }, 1, 0, one_sector);
    check_case("R2 back +6 dB, dive on back", (setup_t){ 0, 60, 0 }, 0, 1, one_sector);
    check_case("R2 front -6 dB, dive on front", (setup_t){ -60, 0, 0 }, 1, 0, one_sector);

    check_case("limit: noise floor alone +5 dB", (setup_t){ 0, 0, 50 }, 1, 1, 0.0);
    return harness_exit();
}


