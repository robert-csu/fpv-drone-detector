#include "../harness.h"
#include "../rng.h"
#include "../power.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#include <math.h>
#include <stdio.h>

#define HOUR 36000u
#define NONE (-200.0)

static double uniform(void){
    return (double)(rng() % 1000000u + 1u) / 1000001.0;
}

static double gauss(void){
    double u = uniform();
    double v = uniform();
    return sqrt(-2.0 * log(u)) * cos(6.283185307179586 * v);
}

static double slow_wobble(double *state, double sigma_db){
    double keep = exp(-0.1 / 2.0);
    *state = keep * *state + sigma_db * sqrt(1.0 - keep * keep) * gauss();
    return *state;
}

static detect_state_t step(detect_t *detect, double front_dbm, uint32_t index){
    detect_window_t window = { .t_ms = index * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = (uint16_t)((int)dbm10_to_adc((int)lround(front_dbm * 10.0)) + (int)(rng() % 5) - 2), .back_mean = 856 };
    return detect_step(detect, &window);
}

static uint32_t false_alarms(double source_dbm, double sigma_db){
    detect_t detect;
    double state = 0.0;
    uint32_t alarms = 0, last = 0;
    detect_init(&detect);

    for(uint32_t i = 1; i <= HOUR; i++){
        double level = (source_dbm <= NONE ? -52.4 : add_dbm(-52.4, source_dbm)) + slow_wobble(&state, sigma_db);
        if(step(&detect, level, i) == DETECT_ALERT){
            if(last == 0 || i - last > 100){
                alarms++;
            }
            last = i;
        }
    }
    return alarms;
}

static double dive_warning(double sigma_db){
    detect_t detect;
    double state = 0.0;
    detect_init(&detect);

    for(uint32_t i = 0; i < 600; i++){
        step(&detect, -52.4 + slow_wobble(&state, sigma_db), i);
    }
    for(uint32_t w = 0; ; w++){
        double range = 3000.0 - 4.0 * (double)w;
        if(range <= 5.0){
            return 0.0;
        }
        double level = add_dbm(-52.4, -52.0 - 20.0 * log10(range / 800.0)) + slow_wobble(&state, sigma_db);
        if(step(&detect, level, 600 + w) == DETECT_ALERT){
            return range / 40.0;
        }
    }
}

static double mean_dive_warning(double sigma_db){
    double sum = 0.0;
    for(int i = 0; i < 20; i++){
        sum += dive_warning(sigma_db);
    }
    return sum / 20.0;
}

static double swinging_dive(double source_dbm, double swing_db){
    detect_t detect;
    detect_init(&detect);
    for(int w = -600; ; w++){
        double range = 3000.0 - 4.0 * (double)w;
        if(w >= 0 && range <= 5.0){
            return 0.0;
        }
        double level = add_dbm(-52.4, source_dbm + swing_db * sin(6.283185307179586 * (double)w / 80.0));
        if(w >= 0){
            level = add_dbm(level, -52.0 - 20.0 * log10(range / 800.0));
        }
        if(step(&detect, level, (uint32_t)(w + 600)) == DETECT_ALERT && w >= 0){
            return range / 40.0;
        }
    }
}

int main(void){
    static const struct { const char *name; double level; } sources[] = {
        { "bare floor", NONE }, { "source at -45 dBm", -45.0 }, { "source at -35 dBm", -35.0 },
    };
    static const double sigmas[] = { 0.5, 1.0, 2.0 };

    for(size_t s = 0; s < sizeof(sigmas) / sizeof(sigmas[0]); s++){
        for(size_t k = 0; k < sizeof(sources) / sizeof(sources[0]); k++){
            uint32_t alarms = false_alarms(sources[k].level, sigmas[s]);
            printf("%.1f dB slow wobble, %-18s %4u alarms per hour\n", sigmas[s], sources[k].name, (unsigned)alarms);
            CHECK(alarms <= 10);
        }
    }
    for(size_t s = 0; s < sizeof(sigmas) / sizeof(sigmas[0]); s++){
        printf("%.1f dB slow wobble, 500 mW dive   mean warning %5.1f s\n", sigmas[s], mean_dive_warning(sigmas[s]));
    }
    for(int swing = 0; swing <= 4; swing += 2){
        printf("dive next to a -48 dBm source swinging %d dB  warning %5.1f s\n", swing, swinging_dive(-48.0, swing));
    }
    printf("sizeof(detect_t) = %zu bytes\n", sizeof(detect_t));
    CHECK(mean_dive_warning(0.5) >= 12.0);
    return harness_exit();
}
