#include "../harness.h"
#include "../rng.h"
#include "../../core/detect.h"
#include "../../core/config.h"

int main(void){
    detect_t detect;
    uint32_t phase_left = 0, mode = 0;
    uint32_t seen_idle = 0, seen_watch = 0, seen_alert = 0;
    detect_init(&detect);

    for(uint32_t i = 0; i < 200000; i++){
        uint16_t front, back;
        detect_window_t window;
        detect_state_t state;

        if(phase_left == 0){
            mode = rng() % 3;
            phase_left = 20 + rng() % 100;
        }
        phase_left--;

        if(mode == 0){
            front = (uint16_t)(rng() % 1000);
            back = (uint16_t)(rng() % 1000);
        }
        else if(mode == 1){
            front = (uint16_t)(1713 + rng() % 2400);
            back = (uint16_t)(rng() %4096);
        }
        else{
            front = (uint16_t)rng();
            back = (uint16_t)rng();
        }

        window.t_ms = rng();
        window.n_blocks = (rng() % 8 == 0) ? 0 : WINDOW_BLOCKS;
        window.front_mean = front;
        window.back_mean = back;

        uint32_t before = detect.qualifying;
        state = detect_step(&detect, &window);

        CHECK_EQ_INT(state, detect.state);
        CHECK(state == DETECT_IDLE || state == DETECT_WATCH || state == DETECT_ALERT);
        CHECK(detect.qualifying <= CONFIRM_WINDOWS);
        if(state == DETECT_IDLE){
            CHECK_EQ_INT(detect.qualifying, 0);
        }
        if(state == DETECT_ALERT){
            CHECK_EQ_INT(detect.qualifying, CONFIRM_WINDOWS);
        }
        if(window.n_blocks == 0){
            CHECK_EQ_INT(detect.qualifying, before > MISS_PENALTY ? before - MISS_PENALTY : 0);
        }

        seen_idle += (state == DETECT_IDLE);
        seen_watch += (state == DETECT_WATCH);
        seen_alert += (state == DETECT_ALERT);
    }

    CHECK(seen_idle > 0);
    CHECK(seen_watch > 0);
    CHECK(seen_alert > 0);
    return harness_exit();

}