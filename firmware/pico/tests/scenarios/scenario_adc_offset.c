// R4: a fixed ADC offset of +/- 20 counts around the floor must not cause an alert

#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

static void run_offset(uint16_t level){
    detect_t detect;
    detect_init(&detect);
    for (uint32_t i = 0; i < 600; i++) { // 60 seconds
        detect_window_t window = { .t_ms = i * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = level, .back_mean = level };
        CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
    }

}

int main(void){
    run_offset(856 + 20);
    run_offset(856 - 20);
    return harness_exit();
}