// US-1/US-4: the confirm window starts when the signal does, not at the start of the stream

#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR 856
#define LOUD  1714
#define QUIET_WINDOWS 20 // 2 seconds of nothing

int main(void){
    detect_t detect;
    uint32_t first_alert = 0;
    detect_init(&detect);

    for (uint32_t i = 1; i <= 100; i++) {
        uint16_t level = (i <= QUIET_WINDOWS) ? FLOOR : LOUD;
        detect_window_t window = { .t_ms = (i - 1) * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = level, .back_mean = level };
        if (detect_step(&detect, &window) == DETECT_ALERT && first_alert == 0) {
            first_alert = i;
        }
    }

    CHECK(first_alert != 0);
    CHECK(first_alert >= QUIET_WINDOWS + CONFIRM_WINDOWS - 1);
    CHECK(first_alert <= QUIET_WINDOWS + CONFIRM_WINDOWS + 1);
    return harness_exit();
}
