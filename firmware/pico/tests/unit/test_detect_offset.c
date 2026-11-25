#include "../harness.h"
#include "../rng.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define N 50000

static int32_t levels[N]; // deci-dBm, all at least 8 dB under the alert level
static detect_state_t reference[N];

static void make_stream(void){
    uint32_t left = 0;
    int32_t level = -524;
    int32_t step = 0;
    for(uint32_t i = 0; i < N; i++){
        if(left == 0){
            left = 40 + rng() % 120;
            level = -524;
            step = (rng() % 2) ? (int32_t)(1 + rng() % 8) : 0;
        }
        left--;
        level += step;
        if(level > -440){
            level = -440;
        }
        levels[i] = level + (int32_t)(rng() % 3) - 1;
    }
}

static detect_state_t run_step(detect_t *detect, uint32_t i, int32_t shift){
    uint16_t counts = dbm10_to_adc(levels[i] + shift);
    detect_window_t window = { .t_ms = i * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = counts, .back_mean = counts };
    return detect_step(detect, &window);
}

int main(void){
    static const int32_t shifts[] = { -100, -50, -7, 1, 13, 50, 100 };
    uint32_t alerts = 0;
    detect_t detect;
    make_stream();

    detect_init(&detect);
    for(uint32_t i = 0; i < N; i++){
        reference[i] = run_step(&detect, i, 0);
        alerts += (reference[i] == DETECT_ALERT);
    }
    CHECK(alerts > 100);

    for(size_t s = 0; s < sizeof(shifts) / sizeof(shifts[0]); s++){
        detect_init(&detect);
        for(uint32_t i = 0; i < N; i++){
            CHECK_EQ_INT(run_step(&detect, i, shifts[s]), reference[i]);
        }
    }
    return harness_exit();
}
