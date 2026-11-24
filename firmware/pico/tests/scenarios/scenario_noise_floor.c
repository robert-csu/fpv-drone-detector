// S 1.6: a signal that stays at the idle floor never produces WATCH or ALERT

#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR 856 // 0.69 V idle, -52.4 dBm

int main(void){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t i = 1; i <= 600; i++){ // 60 seconds of window
        detect_window_t window = { .t_ms = (i-1) * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = FLOOR, .back_mean = FLOOR };
        CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
    }
    return harness_exit();
}