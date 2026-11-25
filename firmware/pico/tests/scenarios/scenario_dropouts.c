#include "../harness.h"
#include "../rng.h"
#include "../power.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#include <math.h>
#include <stdio.h>

static double dive_warning(uint32_t every){
    detect_t detect;
    detect_init(&detect);

    for(uint32_t w = 0; ; w++){
        double range = 3000.0 - 4.0 * (double)w;
        if(range <= 5.0){
            return 0.0;
        }
        double level = add_dbm(-52.4, -52.0 - 20.0 * log10(range / 800.0));
        uint16_t counts = (uint16_t)((int)dbm10_to_adc((int)lround(level * 10.0)) + (int)(rng() % 5) - 2);
        uint16_t gap = (every && w % every == 0) ? 1000 : 0; // the broken window fails the gate
        detect_window_t window = { .t_ms = w * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = counts, .back_mean = 856, .front_gap_permille = gap };
        if(detect_step(&detect, &window) == DETECT_ALERT){
            return range / 40.0;
        }
    }
}

int main(void){
    static const uint32_t every[] = { 0, 40, 20, 10, 5, 4 };
    for(size_t k = 0; k < sizeof(every) / sizeof(every[0]); k++){
        printf("R3  one broken window in %2u      warning %5.1f s\n", (unsigned)every[k], dive_warning(every[k]));
    }
    double clean = dive_warning(0);
    CHECK(clean >= 14.0);
    CHECK(dive_warning(20) >= clean - 2.0);
    CHECK(dive_warning(10) >= clean - 3.0);
    return harness_exit();
}
