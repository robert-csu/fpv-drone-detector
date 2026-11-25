#include "../harness.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define WINDOWS 40

static void run_constant(uint16_t counts, uint16_t gap, detect_state_t *out){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t i = 0; i < WINDOWS; i++){
        detect_window_t window = { .t_ms = i * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = counts, .back_mean = counts, .front_gap_permille = gap, .back_gap_permille = gap };
        out[i] = detect_step(&detect, &window);
    }
}

static void test_gap_above_the_limit_never_qualifies_at_any_level(void){
    static const uint16_t gaps[] = { GAP_MAX_PERMILLE + 1, GAP_MAX_PERMILLE + 2, 100, 500, 999, 1000 };
    detect_state_t states[WINDOWS];

    for(uint32_t counts = 0; counts <= ADC_MAX_COUNTS; counts++){
        for(size_t g = 0; g < sizeof(gaps) / sizeof(gaps[0]); g++){
            run_constant((uint16_t)counts, gaps[g], states);
            for(uint32_t i = 0; i < WINDOWS; i++){
                CHECK_EQ_INT(states[i], DETECT_IDLE);
            }
        }
    }
}

static void test_gaps_up_to_the_limit_behave_like_zero(void){
    static const uint16_t gaps[] = { 1, 10, 25, GAP_MAX_PERMILLE - 1, GAP_MAX_PERMILLE };
    detect_state_t reference[WINDOWS];
    detect_state_t states[WINDOWS];

    for(uint32_t counts = 0; counts <= ADC_MAX_COUNTS; counts++){
        run_constant((uint16_t)counts, 0, reference);
        for(size_t g = 0; g < sizeof(gaps) / sizeof(gaps[0]); g++){
            run_constant((uint16_t)counts, gaps[g], states);
            for(uint32_t i = 0; i < WINDOWS; i++){
                CHECK_EQ_INT(states[i], reference[i]);
            }
        }
    }
}

static void test_ramps_follow_the_same_rule(void){
    for(uint32_t start = 900; start <= 1100; start += 50){
        for(uint32_t step = 1; step <= 4; step++){
            detect_t bursty;
            detect_t within_limit;
            detect_t reference;
            detect_init(&bursty);
            detect_init(&within_limit);
            detect_init(&reference);

            for(uint32_t i = 0; i < 150; i++){
                uint16_t counts = (uint16_t)(start + step * i);
                detect_window_t window = { .t_ms = i * 100u, .n_blocks = WINDOW_BLOCKS, .front_mean = counts, .back_mean = counts };
                window.front_gap_permille = GAP_MAX_RISING_PERMILLE + 1;
                window.back_gap_permille = GAP_MAX_RISING_PERMILLE + 1;
                CHECK_EQ_INT(detect_step(&bursty, &window), DETECT_IDLE);
                window.front_gap_permille = GAP_MAX_PERMILLE;
                window.back_gap_permille = GAP_MAX_PERMILLE;
                detect_state_t at_limit = detect_step(&within_limit, &window);
                window.front_gap_permille = 0;
                window.back_gap_permille = 0;
                CHECK_EQ_INT(at_limit, detect_step(&reference, &window));
            }
        }
    }
}

int main(void){
    test_gap_above_the_limit_never_qualifies_at_any_level();
    test_gaps_up_to_the_limit_behave_like_zero();
    test_ramps_follow_the_same_rule();
    return harness_exit();
}
