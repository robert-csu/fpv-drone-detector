// US-1: a drone diving toward the wearer

#include "../harness.h"
#include "../rng.h"
#include "../../core/detect.h"
#include "../../core/config.h"
#include "../power.h"

#include <math.h>
#include <stdio.h>

#define FLOOR_COUNTS 856
#define START_RANGE_M 3000.0
#define WINDOW_S 0.1

typedef struct{
    const char *name;
    double p800_dbm;
    double speed_mps;
    int front_sees, back_sees;
    int noise_counts;
    double fading_db;
    int expect_alert;
    double min_warning_s;
} dive_case_t;

static int noise(int amplitude){
    return amplitude ? (int)(rng() % (2u * (unsigned)amplitude + 1u)) - amplitude : 0;
}

static uint16_t to_counts(double level_dbm, int noise_counts){
    double c = (level_dbm * 10.0 + 747.0) * 100000.0 / 26079.0;
    long v = (long)(c + 0.5);
    v = add_counts((uint16_t)(v > 0 ? v : 0), FLOOR_COUNTS);
    v += noise(noise_counts);

    if(v < 0) {
        v = 0;
    }
    if(v > ADC_MAX_COUNTS) {
        v = ADC_MAX_COUNTS;
    }
    return (uint16_t)v;
}

static double run_dive(const dive_case_t *dive_case, double *alert_range_m) {
    detect_t detect;
    detect_init(&detect);
    *alert_range_m = 0;
    for(uint32_t i = 0; ; i++) {
        double range = START_RANGE_M - dive_case->speed_mps * (double)i * WINDOW_S;
        if (range <= 5.0){
            return 0.0;
        }
        double fade = dive_case->fading_db ? ((double)(rng() % 2001) / 1000.0 - 1.0) * dive_case->fading_db : 0.0;
        double level = dive_case->p800_dbm - 20.0 * log10(range / 800.0) + fade;
        detect_window_t window = { .t_ms = i * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = dive_case->front_sees ? to_counts(level, dive_case->noise_counts) : (uint16_t)FLOOR_COUNTS, .back_mean = dive_case->back_sees ? to_counts(level, dive_case->noise_counts) : (uint16_t)FLOOR_COUNTS };
        if (detect_step(&detect, &window) == DETECT_ALERT) {
            *alert_range_m = range;
            return range / dive_case->speed_mps;
        }
    }
}

int main(void){
    static const dive_case_t cases[] = {
//          name                      P800  v   F B noise fade alert guard
        { "500 mW, 40 m/s",           -52, 40,  1, 1, 2,  0.0, 1, 18  },
        { "500 mW, 30 m/s",           -52, 30,  1, 1, 2,  0.0, 1, 21  },
        { "500 mW, 20 m/s",           -52, 20,  1, 1, 2,  0.0, 1, 28  },
        { "+10 dB, 40 m/s",           -42, 40,  1, 1, 2,  0.0, 1, 34  },
        { "-10 dB, 40 m/s",           -62, 40,  1, 1, 2,  0.0, 1, 6   },
        { "500 mW, back sector only", -52, 40,  0, 1, 2,  0.0, 1, 18  },
        { "500 mW, front sector only",-52, 40,  1, 0, 2,  0.0, 1, 18  },
        { "500 mW, 2 dB fading",      -52, 40,  1, 1, 2,  2.0, 1, 18  },
        { "far below floor",          -80, 40,  1, 1, 2,  0.0, 0, 0   },
    };

    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        double range, warn = run_dive(&cases[k], &range);
        printf("%-28s alert at %6.0f m, warning %5.1f s\n", cases[k].name, range, warn);
        if (cases[k].expect_alert) {
            CHECK(warn >= cases[k].min_warning_s);
        }
        else{
            CHECK(warn == 0.0);
        }
    }

    return harness_exit();
}