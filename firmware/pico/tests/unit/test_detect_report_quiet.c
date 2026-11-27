#include "../harness.h"
#include "../../core/calib.h"
#include "../../core/detect.h"

#define FLOOR_DBM10 (-524)

static void check_quiet_channel(int front){
    detect_t detect;
    detect_init(&detect);
    uint16_t floor = dbm10_to_adc(FLOOR_DBM10);
    for(int i = 0; i < 160; i++){
        uint16_t quiet = i < 60 ? floor : dbm10_to_adc(-500 + 2 * (i - 60));
        detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = floor, .back_mean = floor,
            .front_gap_permille = 1000, .back_gap_permille = 1000,
            .front_quiet = front ? quiet : floor, .back_quiet = front ? floor : quiet };
        detect_step(&detect, &window);
    }
    CHECK_NEAR(detect.slope, 2000, 100);
    CHECK_NEAR(detect.level, -302, 2);
}

int main(void){
    check_quiet_channel(1);
    check_quiet_channel(0);
    return harness_exit();
}
