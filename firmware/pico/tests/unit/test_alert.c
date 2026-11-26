#include "../harness.h"
#include "../../core/alert.h"

static alert_t alert;

static alert_tier_t feed(uint32_t n, int alerting, int32_t slope, int32_t level){
    alert_tier_t tier = alert.tier;
    for(uint32_t i = 0; i < n; i++){
        tier = alert_step(&alert, alerting, slope, level);
    }
    return tier;
}

static void test_nothing_without_an_alert(void){
    alert_init(&alert);
    CHECK_EQ_INT(feed(100, 0, 2000, -200), TIER_NONE);
}

static void test_the_rise_rate_picks_the_tier(void){
    alert_init(&alert);
    CHECK_EQ_INT(feed(1, 1, SLOPE_MIN_MDB_PER_S, -400), TIER_2);
    CHECK_EQ_INT(feed(1, 1, TIER_FAST_MDB_PER_S - 1, -400), TIER_2);
    CHECK_EQ_INT(feed(1, 1, TIER_FAST_MDB_PER_S, -400), TIER_3);
}

static void test_a_steady_source_buzzes_briefly_then_is_silent(void){
    alert_init(&alert);
    CHECK_EQ_INT(feed(TIER_SHORT_WINDOWS - 1, 1, 0, -200), TIER_1);
    CHECK_EQ_INT(feed(1, 1, 0, -200), TIER_NONE);
    CHECK_EQ_INT(feed(5000, 1, 0, -200), TIER_NONE);
}

static void test_a_silenced_source_must_get_3_db_stronger(void){
    alert_init(&alert);
    feed(TIER_SHORT_WINDOWS, 1, 0, -200);
    CHECK_EQ_INT(feed(50, 1, 900, -200 + TIER_RISE_AGAIN_DBM10 - 1), TIER_NONE);
    CHECK_EQ_INT(feed(1, 1, 900, -200 + TIER_RISE_AGAIN_DBM10), TIER_3);
}

static void test_a_silenced_source_that_goes_away_is_forgotten(void){
    alert_init(&alert);
    feed(TIER_SHORT_WINDOWS, 1, 0, -200);
    feed(TIER_DOWN_WINDOWS, 0, 0, -500);
    CHECK_EQ_INT(feed(1, 1, 0, -200), TIER_1);
}

static void test_stepping_down_waits(void){
    alert_init(&alert);
    feed(1, 1, 900, -400);
    CHECK_EQ_INT(feed(TIER_DOWN_WINDOWS - 1, 1, 200, -400), TIER_3);
    CHECK_EQ_INT(feed(1, 1, 200, -400), TIER_2);
    CHECK_EQ_INT(feed(1, 1, 900, -400), TIER_3);
}

static void test_a_risen_signal_that_holds_keeps_a_buzz(void){
    alert_init(&alert);
    feed(10, 1, 900, -300);
    CHECK_EQ_INT(feed(TIER_DOWN_WINDOWS, 0, 0, -310), TIER_1);
    CHECK_EQ_INT(feed(TIER_HELD_WINDOWS - 2, 0, 0, -310), TIER_1);
    CHECK_EQ_INT(feed(1, 0, 0, -310), TIER_NONE);
    CHECK_EQ_INT(feed(5000, 0, 0, -310), TIER_NONE);
    CHECK_EQ_INT(feed(1, 1, 900, -310 + TIER_RISE_AGAIN_DBM10), TIER_3);
}

static void test_it_clears_after_the_signal_leaves(void){
    alert_init(&alert);
    feed(10, 1, 900, -300);
    CHECK_EQ_INT(feed(TIER_DOWN_WINDOWS - 1, 0, 0, -500), TIER_3);
    CHECK_EQ_INT(feed(1, 0, 0, -500), TIER_NONE);
}

static void test_one_missed_window_changes_nothing(void){
    alert_init(&alert);
    feed(10, 1, 900, -300);
    CHECK_EQ_INT(feed(1, 0, 0, -300), TIER_3);
}

int main(void){
    test_nothing_without_an_alert();
    test_the_rise_rate_picks_the_tier();
    test_a_steady_source_buzzes_briefly_then_is_silent();
    test_a_silenced_source_must_get_3_db_stronger();
    test_a_silenced_source_that_goes_away_is_forgotten();
    test_stepping_down_waits();
    test_a_risen_signal_that_holds_keeps_a_buzz();
    test_it_clears_after_the_signal_leaves();
    test_one_missed_window_changes_nothing();
    return harness_exit();
}