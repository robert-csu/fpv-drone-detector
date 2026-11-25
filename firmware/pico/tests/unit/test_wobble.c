#include "../harness.h"
#include "../../core/wobble.h"

#define FIRST_LEARN (WOBBLE_LAG_WINDOWS + 1)

static void feed(wobble_t *wobble, int32_t level, uint32_t n, int learn){
    for(uint32_t i = 0; i < n; i++){
        wobble_update(wobble, level, learn);
    }
}

static void test_recent_is_the_mean_of_the_last_second(void){
    wobble_t wobble;
    wobble_init(&wobble);
    CHECK_EQ_INT(wobble_recent_dbm10(&wobble), 0);
    wobble_update(&wobble, -400, 1);
    CHECK_EQ_INT(wobble_recent_dbm10(&wobble), -400);
    wobble_update(&wobble, -420, 1);
    CHECK_EQ_INT(wobble_recent_dbm10(&wobble), -410);
    feed(&wobble, -500, WOBBLE_MEAN_WINDOWS, 1);
    CHECK_EQ_INT(wobble_recent_dbm10(&wobble), -500);
}

static void test_recent_survives_wrapping(void){
    wobble_t wobble;
    wobble_init(&wobble);
    feed(&wobble, -500, WOBBLE_LAG_WINDOWS - 5, 1);
    feed(&wobble, -300, 10, 1);
    CHECK_EQ_INT(wobble_recent_dbm10(&wobble), -300);
}

static void test_ready_after_exactly_enough_values(void){
    wobble_t wobble;
    wobble_init(&wobble);
    feed(&wobble, -400, FIRST_LEARN + WOBBLE_READY_WINDOWS - 2, 1);
    CHECK(!wobble_ready(&wobble));
    wobble_update(&wobble, -400, 1);
    CHECK(wobble_ready(&wobble));
}

static void test_a_constant_level_gets_the_minimum_margin(void){
    wobble_t wobble;
    wobble_init(&wobble);
    feed(&wobble, -400, 1000, 1);
    CHECK_EQ_INT(wobble.dev, 0);
    CHECK_EQ_INT(wobble_threshold_dbm10(&wobble), -400 + WOBBLE_MIN_MARGIN_DBM10);
}

static void test_a_wobbling_level_gets_a_wider_margin(void){
    wobble_t wobble;
    wobble_init(&wobble);
    for(uint32_t i = 0; i < 5000; i++){ // 4 s at -380, 4 s at -420
        wobble_update(&wobble, (i / 40) % 2 ? -380 : -420, 1);
    }
    CHECK(wobble_threshold_dbm10(&wobble) > -400 + 3 * WOBBLE_MIN_MARGIN_DBM10 / 2);
    CHECK(wobble_threshold_dbm10(&wobble) < -400 + 60);
}

static void test_the_margin_is_capped(void){
    wobble_t wobble;
    wobble_init(&wobble);
    for(uint32_t i = 0; i < 5000; i++){
        wobble_update(&wobble, (i / 40) % 2 ? -200 : -500, 1);
    }
    CHECK_EQ_INT(wobble_threshold_dbm10(&wobble) - wobble.avg / WOBBLE_SCALE, WOBBLE_MAX_MARGIN_DBM10);
}

static void test_a_new_rise_is_not_learned_yet(void){
    wobble_t wobble;
    wobble_init(&wobble);
    feed(&wobble, -500, 1000, 1);
    int32_t before = wobble_threshold_dbm10(&wobble);
    feed(&wobble, -300, WOBBLE_LAG_WINDOWS - WOBBLE_MEAN_WINDOWS, 1);
    CHECK_EQ_INT(wobble_threshold_dbm10(&wobble), before);
}

static void test_nothing_is_learned_when_told_not_to(void){
    wobble_t wobble;
    wobble_init(&wobble);
    feed(&wobble, -500, 1000, 1);
    int32_t before = wobble_threshold_dbm10(&wobble);
    feed(&wobble, -300, 1000, 0);
    CHECK_EQ_INT(wobble_threshold_dbm10(&wobble), before);
}

static void test_it_follows_a_new_level_closely(void){
    wobble_t wobble;
    wobble_init(&wobble);
    feed(&wobble, -500, 1000, 1);
    feed(&wobble, -400, 20000, 1); // about half an hour later
    CHECK_NEAR(wobble.avg / WOBBLE_SCALE, -400, 1);
    CHECK_NEAR(wobble.dev / WOBBLE_SCALE, 0, 1);
}

int main(void){
    test_recent_is_the_mean_of_the_last_second();
    test_recent_survives_wrapping();
    test_ready_after_exactly_enough_values();
    test_a_constant_level_gets_the_minimum_margin();
    test_a_wobbling_level_gets_a_wider_margin();
    test_the_margin_is_capped();
    test_a_new_rise_is_not_learned_yet();
    test_nothing_is_learned_when_told_not_to();
    test_it_follows_a_new_level_closely();
    return harness_exit();
}
