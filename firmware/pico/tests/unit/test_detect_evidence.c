#include "../harness.h"
#include "../rng.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#define FLOOR 856
#define STRONG 1800

static detect_state_t feed(detect_t *detect, int hit){
    detect_window_t window = { .n_blocks = WINDOW_BLOCKS, .front_mean = hit ? STRONG : FLOOR, .back_mean = FLOOR };
    return detect_step(detect, &window);
}

static void feed_n(detect_t *detect, uint32_t n, int hit){
    for(uint32_t i = 0; i < n; i++){
        feed(detect, hit);
    }
}

static void test_a_miss_subtracts_the_penalty(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, 10, 1);
    CHECK_EQ_INT(feed(&detect, 0), DETECT_WATCH);
    CHECK_EQ_INT(detect.qualifying, 10 - MISS_PENALTY);
}

static void test_the_count_stops_at_zero(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, 2, 1);
    CHECK_EQ_INT(feed(&detect, 0), DETECT_IDLE);
    CHECK_EQ_INT(detect.qualifying, 0);
}

static void test_the_count_stops_at_confirm(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, 100, 1);
    CHECK_EQ_INT(detect.qualifying, CONFIRM_WINDOWS);
    CHECK_EQ_INT(feed(&detect, 0), DETECT_WATCH);
    CHECK_EQ_INT(detect.qualifying, CONFIRM_WINDOWS - MISS_PENALTY);
}

static int ever_alerts(uint32_t hits_per_miss){
    detect_t detect;
    detect_init(&detect);
    for(uint32_t cycle = 0; cycle < 100; cycle++){
        for(uint32_t i = 0; i < hits_per_miss; i++){
            if(feed(&detect, 1) == DETECT_ALERT){
                return 1;
            }
        }
        feed(&detect, 0);
    }
    return 0;
}

static void test_more_than_three_hits_per_miss_are_needed(void){
    CHECK_EQ_INT(ever_alerts(MISS_PENALTY), 0);
    CHECK_EQ_INT(ever_alerts(MISS_PENALTY + 1), 1);
}

static void test_an_empty_window_costs_a_miss_and_clears_the_history(void){
    detect_t detect;
    detect_init(&detect);
    feed_n(&detect, 10, 1);
    detect_window_t empty = { .n_blocks = 0 };
    detect_step(&detect, &empty);
    CHECK_EQ_INT(detect.qualifying, 10 - MISS_PENALTY);
    CHECK_EQ_INT(detect.front.history_n, 0);
}

static void test_random_streams_match_a_simple_model(void){
    for(uint32_t round = 0; round < 200; round++){
        detect_t detect;
        detect_init(&detect);
        int32_t model = 0;
        uint32_t hits = 0;
        uint32_t percent = 50 + rng() % 50;
        for(uint32_t i = 0; i < 300; i++){
            int hit = rng() % 100 < percent;
            hits += (uint32_t)hit;
            model += hit ? 1 : -MISS_PENALTY;
            if(model < 0){
                model = 0;
            }
            if(model > CONFIRM_WINDOWS){
                model = CONFIRM_WINDOWS;
            }
            detect_state_t state = feed(&detect, hit);
            CHECK_EQ_INT(detect.qualifying, model);
            if(state == DETECT_ALERT){
                CHECK(hits >= CONFIRM_WINDOWS);
            }
        }
    }
}

int main(void){
    test_a_miss_subtracts_the_penalty();
    test_the_count_stops_at_zero();
    test_the_count_stops_at_confirm();
    test_more_than_three_hits_per_miss_are_needed();
    test_an_empty_window_costs_a_miss_and_clears_the_history();
    test_random_streams_match_a_simple_model();
    return harness_exit();
}
