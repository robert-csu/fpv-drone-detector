#include "../harness.h"
#include "../../core/window.h"

#define FLOOR 856
#define THRESHOLD 900

static window_builder_t builder;
static uint16_t front[BLOCK_SAMPLES];
static uint16_t back[BLOCK_SAMPLES];

static void fill(uint16_t *block, uint16_t high, uint16_t low, size_t high_samples){
    for(size_t i = 0; i < BLOCK_SAMPLES; i++){
        block[i] = i < high_samples ? high : low;
    }
}

static int add(uint32_t t_ms, detect_window_t *out){
    return window_builder_add(&builder, front, back, THRESHOLD, THRESHOLD, t_ms, out);
}

static detect_window_t whole_window(void){
    detect_window_t out = { 0 };
    for(int i = 0; i < WINDOW_BLOCKS; i++){
        add((uint32_t)i * 10u, &out);
    }
    return out;
}

static void test_split(void){
    static const uint16_t both[6] = { 1, 2, 3, 4, 5, 6 };
    uint16_t f[3] = { 0 }, b[3] = { 0 };
    window_split(both, 3, f, b);
    CHECK_EQ_INT(f[0], 1);
    CHECK_EQ_INT(b[0], 2);
    CHECK_EQ_INT(f[2], 5);
    CHECK_EQ_INT(b[2], 6);
}

static void test_a_window_needs_every_block(void){
    detect_window_t out = { 0 };
    window_builder_init(&builder);
    fill(front, 2000, 2000, BLOCK_SAMPLES);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    for(int i = 0; i < WINDOW_BLOCKS - 1; i++){
        CHECK_EQ_INT(add((uint32_t)i * 10u, &out), 0);
    }
    CHECK_EQ_INT(add(90, &out), 1);
    CHECK_EQ_INT(out.t_ms, 90);
    CHECK_EQ_INT(out.n_blocks, WINDOW_BLOCKS);
}

static void test_continuous_front_and_idle_back(void){
    window_builder_init(&builder);
    fill(front, 2000, 2000, BLOCK_SAMPLES);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    detect_window_t out = whole_window();
    CHECK_EQ_INT(out.front_mean, 2000);
    CHECK_EQ_INT(out.front_gap_permille, 0);
    CHECK_EQ_INT(out.front_quiet, 2000);
    CHECK_EQ_INT(out.back_mean, FLOOR);
    CHECK_EQ_INT(out.back_gap_permille, 1000);
    CHECK_EQ_INT(out.back_quiet, FLOOR);
}

static void test_bursts_give_a_gap_and_a_low_quiet_level(void){
    window_builder_init(&builder);
    fill(front, 2000, FLOOR, BLOCK_SAMPLES / 2);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    detect_window_t out = whole_window();
    CHECK_EQ_INT(out.front_mean, 1428);
    CHECK_EQ_INT(out.front_gap_permille, 500);
    CHECK_EQ_INT(out.front_quiet, FLOOR);
}

static void test_blocks_are_combined(void){
    detect_window_t out = { 0 };
    window_builder_init(&builder);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    for(int i = 0; i < WINDOW_BLOCKS; i++){
        uint16_t level = (uint16_t)(1000 + 10 * i);
        fill(front, level, level, BLOCK_SAMPLES);
        add((uint32_t)i * 10u, &out);
    }
    CHECK_EQ_INT(out.front_mean, 1045);
    CHECK_EQ_INT(out.front_quiet, 1000);
}

static void test_each_sector_has_its_own_threshold(void){
    detect_window_t out = { 0 };
    window_builder_init(&builder);
    fill(front, 1000, 1000, BLOCK_SAMPLES);
    fill(back, 1000, 1000, BLOCK_SAMPLES);
    for(int i = 0; i < WINDOW_BLOCKS; i++){
        window_builder_add(&builder, front, back, 900, 1100, 0, &out);
    }
    CHECK_EQ_INT(out.front_gap_permille, 0);
    CHECK_EQ_INT(out.back_gap_permille, 1000);
}

static void test_the_next_window_starts_empty(void){
    window_builder_init(&builder);
    fill(front, FLOOR, FLOOR, BLOCK_SAMPLES);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    whole_window();
    fill(front, 3000, 3000, BLOCK_SAMPLES);
    detect_window_t out = whole_window();
    CHECK_EQ_INT(out.front_mean, 3000);
    CHECK_EQ_INT(out.front_quiet, 3000);
}

static void test_a_dropped_window_is_empty_and_only_that_one(void){
    detect_window_t out = { 0 };
    window_builder_init(&builder);
    fill(front, 2000, 2000, BLOCK_SAMPLES);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    add(0, &out);
    window_builder_drop(&builder);
    int done = 0;
    for(int i = 1; i < WINDOW_BLOCKS; i++){
        done = add((uint32_t)i * 10u, &out);
    }
    CHECK_EQ_INT(done, 1);
    CHECK_EQ_INT(out.n_blocks, 0);
    out = whole_window();
    CHECK_EQ_INT(out.n_blocks, WINDOW_BLOCKS);
}

static void test_samples_reach_the_detector(void){
    detect_t detect;
    detect_init(&detect);
    window_builder_init(&builder);
    fill(front, 1800, 1800, BLOCK_SAMPLES);
    fill(back, FLOOR, FLOOR, BLOCK_SAMPLES);
    detect_state_t state = DETECT_IDLE;
    for(uint32_t w = 0; w < CONFIRM_WINDOWS; w++){
        detect_window_t out = { 0 };
        for(int i = 0; i < WINDOW_BLOCKS; i++){
            window_builder_add(&builder, front, back, detect_duty_threshold(&detect.front), detect_duty_threshold(&detect.back), w * 100u, &out);
        }
        state = detect_step(&detect, &out);
    }
    CHECK_EQ_INT(state, DETECT_ALERT);
}

static void test_flat_means_not_even_noise(void){
    window_builder_init(&builder);
    fill(front, 1500, 1500, BLOCK_SAMPLES);
    fill(back, 858, 856, BLOCK_SAMPLES / 2);
    detect_window_t out = whole_window();
    CHECK_EQ_INT(out.front_flat, 1);
    CHECK_EQ_INT(out.back_flat, 0);
}


int main(void){
    test_split();
    test_a_window_needs_every_block();
    test_continuous_front_and_idle_back();
    test_bursts_give_a_gap_and_a_low_quiet_level();
    test_blocks_are_combined();
    test_each_sector_has_its_own_threshold();
    test_the_next_window_starts_empty();
    test_a_dropped_window_is_empty_and_only_that_one();
    test_samples_reach_the_detector();
    test_flat_means_not_even_noise();
    return harness_exit();
}