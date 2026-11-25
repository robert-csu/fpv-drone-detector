#include "../harness.h"
#include "../rng.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define N 20000

static uint16_t front[N], back[N];
static uint16_t front_gap[N], back_gap[N];
static uint32_t blocks[N];
static detect_state_t out_a[N], out_b[N];

static void make_stream(void){
    uint32_t phase_left = 0, mode = 0, ramp_counts = 0, ramp_step = 0;
    uint16_t phase_front_gap = 0, phase_back_gap = 0;
    for (uint32_t i = 0; i < N; i++) {
        if(phase_left == 0){
            mode = rng() % 4;
            phase_left = 20 + rng() % 100;
            ramp_counts = 900 + rng() % 150;
            ramp_step = 1 + rng() % 3;
            phase_front_gap = (rng() % 3 == 0) ? (uint16_t)(60 + rng() % 941) : 0;
            phase_back_gap = (rng() % 3 == 0) ? (uint16_t)(60 + rng() % 941) : 0;
        }
        phase_left--;
        if(mode == 3){
            front[i] = (uint16_t)ramp_counts;
            back[i] = (uint16_t)(rng() % 900);
            ramp_counts += ramp_step;
        }
        else if(mode == 0){
            front[i] = (uint16_t)(rng() % 1000);
            back[i] = (uint16_t)(rng() % 1000);
        }
        else if(mode == 1){
            front[i] = (uint16_t)(1713 + rng() % 2400);
            back[i] = (uint16_t)(rng() % 4096);
        }
        else{
            front[i] = (uint16_t)rng();
            back[i] = (uint16_t)rng();
        }
        blocks[i] = (rng() % 40 == 0) ? 0 : WINDOW_BLOCKS; // an empty window now and then
        front_gap[i] = phase_front_gap;
        back_gap[i] = phase_back_gap;
        if(rng() % 50 == 0){ // now and then both sectors read exactly the same
            back[i] = front[i];
        }
    }
}

static void run(detect_state_t *out, const uint16_t *front_ptr, const uint16_t *back_ptr, const uint16_t *front_gap_ptr, const uint16_t *back_gap_ptr, uint32_t t_offset){
    detect_t detect;
    detect_init(&detect);
    for (uint32_t i = 0; i < N; i++) {
        detect_window_t window = { .t_ms = i * 100u + t_offset, .n_blocks = blocks[i], .front_mean = front_ptr[i], .back_mean = back_ptr[i], .front_gap_permille = front_gap_ptr[i], .back_gap_permille = back_gap_ptr[i]};
        out[i] = detect_step(&detect, &window);
    }
}

static uint32_t count_state(const detect_state_t *states, detect_state_t target){
    uint32_t n = 0;
    for (uint32_t i = 0; i < N; i++) {
        if (states[i] == target) {
            n++;
        }
    }
    return n;
}

int main(void){
    make_stream();

    // test with normal buffers
    run(out_a, front, back, front_gap, back_gap, 0);
    CHECK(count_state(out_a, DETECT_IDLE) > 100);
    CHECK(count_state(out_a, DETECT_WATCH) > 100);
    CHECK(count_state(out_a, DETECT_ALERT) > 100);

    // wrap of the 32-bit timestamp
    run(out_b, front, back, front_gap, back_gap, 0xFFFF0000u);
    for (uint32_t i = 0; i < N; i++){
        CHECK_EQ_INT(out_b[i], out_a[i]);
    }

    // test with swapped front and back buffers
    run(out_b, back, front, back_gap, front_gap, 0);
    for (uint32_t i = 0; i < N; i++){
        CHECK_EQ_INT(out_b[i], out_a[i]);
    }

    for(uint32_t split = 500; split + 200 <= N; split += 977){
        detect_t long_run, fresh;
        detect_window_t empty = { .t_ms = 0, .n_blocks = 0, .front_mean = 4000, .back_mean = 4000 };
        detect_init(&long_run);
        detect_init(&fresh);
        for (uint32_t i = 0; i < split; i++) {
            detect_window_t window = { .t_ms = i * 100u, .n_blocks = blocks[i], .front_mean = front[i], .back_mean = back[i] };
            detect_step(&long_run, &window);
        }
        detect_step(&long_run, &empty);
        detect_step(&fresh, &empty);
        fresh.front.baseline = long_run.front.baseline; // the ambient estimate is meant to survive an empty window
        fresh.back.baseline = long_run.back.baseline;
        fresh.front.wobble = long_run.front.wobble; // learned wobble survives an empty window, like the baseline
        fresh.back.wobble = long_run.back.wobble;
        fresh.qualifying = long_run.qualifying; // an empty window only takes the penalty off the count
        fresh.state = long_run.state;
        for (uint32_t i = split; i < split + 200; i++){
            detect_window_t window = { .t_ms = i * 100u, .n_blocks = blocks[i], .front_mean = front[i], .back_mean = back[i] };
            CHECK_EQ_INT(detect_step(&long_run, &window), detect_step(&fresh, &window));
        }
    }
    return harness_exit();
}