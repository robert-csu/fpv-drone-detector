#include "../harness.h"
#include "../rng.h"
#include "../../core/fusion.h"

static fusion_t fusion;

static alert_tier_t feed(uint32_t n, alert_tier_t tier, int32_t level, int32_t slope, int walking, int turned){
    alert_tier_t out = TIER_NONE;
    for(uint32_t i = 0; i < n; i++){
        out = fusion_step(&fusion, tier, level, slope, walking, turned);
    }
    return out;
}

static void turn_near_a_source(void){
    fusion_init(&fusion);
    feed(100, TIER_NONE, -400, 0, 0, 0);
    feed(20, TIER_NONE, -400, 0, 0, 1);
}

static void test_standing_still_changes_nothing(void){
    fusion_init(&fusion);
    CHECK_EQ_INT(feed(10, TIER_3, -300, 2000, 0, 0), TIER_3);
    CHECK_EQ_INT(feed(10, TIER_2, -300, 300, 0, 0), TIER_2);
}

static void test_an_alert_after_a_turn_is_gentle(void){
    turn_near_a_source();
    CHECK_EQ_INT(feed(1, TIER_3, -390, 2000, 0, 0), TIER_1);
}

static void test_it_upgrades_when_3_db_stronger_than_before(void){
    turn_near_a_source();
    CHECK_EQ_INT(feed(1, TIER_3, -400 + FUSION_TURN_MARGIN_DBM10, 2000, 0, 0), TIER_1);
    CHECK_EQ_INT(feed(1, TIER_3, -400 + FUSION_TURN_MARGIN_DBM10 + 1, 2000, 0, 0), TIER_3);
    CHECK_EQ_INT(feed(1, TIER_3, -390, 2000, 0, 0), TIER_3);
}

static void test_the_turn_is_forgotten_after_8_s(void){
    turn_near_a_source();
    CHECK_EQ_INT(feed(FUSION_TURN_HOLD_WINDOWS - 1, TIER_2, -390, 300, 0, 0), TIER_1);
    CHECK_EQ_INT(feed(1, TIER_2, -390, 300, 0, 0), TIER_2);
}

static void test_an_alert_already_sounding_is_not_lowered(void){
    fusion_init(&fusion);
    feed(100, TIER_NONE, -400, 0, 0, 0);
    feed(5, TIER_2, -380, 300, 0, 0);
    CHECK_EQ_INT(feed(5, TIER_2, -380, 300, 0, 1), TIER_2);
    CHECK_EQ_INT(feed(5, TIER_2, -380, 300, 1, 0), TIER_2);
}

static void test_an_alert_while_walking_is_gentle_until_it_rises_fast(void){
    fusion_init(&fusion);
    CHECK_EQ_INT(feed(5, TIER_3, -350, FUSION_WALK_FAST_MDB_PER_S - 1, 1, 0), TIER_1);
    CHECK_EQ_INT(feed(1, TIER_3, -350, FUSION_WALK_FAST_MDB_PER_S, 1, 0), TIER_3);
    CHECK_EQ_INT(feed(1, TIER_2, -350, 300, 1, 0), TIER_2);
}

static void test_stopping_removes_the_walking_excuse(void){
    fusion_init(&fusion);
    feed(5, TIER_2, -350, 300, 1, 0);
    CHECK_EQ_INT(feed(1, TIER_2, -350, 300, 0, 0), TIER_2);
}

static void test_motion_can_only_lower_to_tier_1(void){
    fusion_init(&fusion);
    for(uint32_t i = 0; i < 200000; i++){
        alert_tier_t tier = (alert_tier_t)(rng() % 4);
        int32_t level = -(int32_t)(rng() % 600);
        int32_t slope = (int32_t)(rng() % 3000) - 500;
        alert_tier_t out = fusion_step(&fusion, tier, level, slope, (int)(rng() % 2), rng() % 20 == 0);
        CHECK((out == TIER_NONE) == (tier == TIER_NONE));
        CHECK(out == tier || out == TIER_1);
    }
}

static void test_repeated_turns_do_not_move_the_mark(void){
    turn_near_a_source();
    feed(30, TIER_NONE, -390, 0, 0, 0);
    feed(20, TIER_NONE, -380, 0, 0, 1); // second turn while still held
    CHECK_EQ_INT(fusion.before_turn, -400);
}

static void test_a_later_turn_sets_a_new_mark(void){
    turn_near_a_source();
    feed(FUSION_TURN_HOLD_WINDOWS + 50, TIER_NONE, -350, 0, 0, 0);
    feed(20, TIER_NONE, -350, 0, 0, 1);
    CHECK_EQ_INT(fusion.before_turn, -350);
}

static void test_a_clear_approach_always_gets_through(void){
    for(int round = 0; round < 20000; round++){
        fusion_init(&fusion);
        for(int i = 0; i < 60; i++){
            fusion_step(&fusion, (alert_tier_t)(rng() % 4), -400 - (int32_t)(rng() % 100), (int32_t)(rng() % 900), (int)(rng() % 2), rng() % 10 == 0);
        }
        CHECK_EQ_INT(feed(1, TIER_3, -100, FUSION_WALK_FAST_MDB_PER_S, (int)(rng() % 2), (int)(rng() % 2)), TIER_3);
    }
}

int main(void){
    test_standing_still_changes_nothing();
    test_an_alert_after_a_turn_is_gentle();
    test_it_upgrades_when_3_db_stronger_than_before();
    test_the_turn_is_forgotten_after_8_s();
    test_an_alert_already_sounding_is_not_lowered();
    test_an_alert_while_walking_is_gentle_until_it_rises_fast();
    test_stopping_removes_the_walking_excuse();
    test_motion_can_only_lower_to_tier_1();
    test_repeated_turns_do_not_move_the_mark();
    test_a_later_turn_sets_a_new_mark();
    test_a_clear_approach_always_gets_through();
    return harness_exit();
}