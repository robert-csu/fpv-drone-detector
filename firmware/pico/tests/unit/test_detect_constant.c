#include "../harness.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"


// 1 s of idle floor so the baseline is the floor, then an empty window to clear the history
static void prime(detect_t *detect){
    detect_window_t quiet = { .n_blocks = WINDOW_BLOCKS, .front_mean = 856, .back_mean = 856 };
    for(int i = 0; i < BASELINE_WARMUP_WINDOWS; i++){
        detect_step(detect, &quiet);
    }
    detect_window_t empty = { .n_blocks = 0 };
    detect_step(detect, &empty);
}

int main(void){
    for (uint32_t counts = 0; counts <= ADC_MAX_COUNTS; counts++) {
        detect_t detect;
        detect_init(&detect);
        prime(&detect);
        int loud = adc_to_dbm10(counts) >= ALERT_LEVEL_DBM10;

        for (uint32_t i = 0; i < 200; i++) {
            detect_window_t window = { .t_ms = i * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = (uint16_t)counts, .back_mean = (uint16_t)counts };
            detect_state_t state = detect_step(&detect, &window);

            if(!loud){
                CHECK_EQ_INT(state, DETECT_IDLE);
            }
            else if(i + 1 >= CONFIRM_WINDOWS){
                CHECK_EQ_INT(state, DETECT_ALERT);
            }
        }
    }
    return harness_exit();
}