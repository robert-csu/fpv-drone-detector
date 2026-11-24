// S 4.1 (no IMU): a loud, continous signal must reach ALERT within confirm window

#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define LOUD 1714 // exactly -30 dBm

int main(void){
    detect_t detect;
    uint32_t first_alert = 0;

    detect_init(&detect);
    for(uint32_t i = 1; i <= 50; i++){ // 5 seconds of window
        detect_window_t window = { .t_ms = (i-1) * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = LOUD, .back_mean = LOUD };
        if(detect_step(&detect, &window) == DETECT_ALERT && first_alert == 0){
            first_alert = i;
        }
    }

    CHECK(first_alert != 0);
    CHECK(first_alert >= CONFIRM_WINDOWS - 1 && first_alert <= CONFIRM_WINDOWS + 1);
    CHECK_EQ_INT(detect.state, DETECT_ALERT);
    return harness_exit();
}