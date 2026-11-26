#include "../harness.h"
#include "../../core/health.h"

#include <string.h>

#define GOOD 856

static void test_reason_names(void){
    CHECK(strcmp(health_reason_name(HEALTH_LOW), "low") == 0);
    CHECK(strcmp(health_reason_name(HEALTH_RAILED), "railed") == 0);
    CHECK(strcmp(health_reason_name(HEALTH_FLAT), "flat") == 0);
    CHECK(strcmp(health_reason_name(HEALTH_OK), "ok") == 0);
}

static void test_classify(void){
    CHECK_EQ_INT(health_classify(GOOD, 0), HEALTH_OK);
    CHECK_EQ_INT(health_classify(0, 1), HEALTH_LOW);
    CHECK_EQ_INT(health_classify(HEALTH_LOW_COUNTS - 1, 0), HEALTH_LOW);
    CHECK_EQ_INT(health_classify(HEALTH_LOW_COUNTS, 0), HEALTH_OK);
    CHECK_EQ_INT(health_classify(HEALTH_RAIL_COUNTS - 1, 0), HEALTH_OK);
    CHECK_EQ_INT(health_classify(HEALTH_RAIL_COUNTS, 0), HEALTH_RAILED);
    CHECK_EQ_INT(health_classify(4095, 1), HEALTH_RAILED);
    CHECK_EQ_INT(health_classify(1500, 1), HEALTH_FLAT);
}

static int feed(sector_health_t *health, uint32_t n, uint16_t mean){
    int changes = 0;
    for(uint32_t i = 0; i < n; i++){
        changes += health_sector_update(health, mean, 0);
    }
    return changes;
}

static void test_it_fails_after_exactly_enough_bad_windows(void){
    sector_health_t health;
    health_sector_init(&health);
    CHECK_EQ_INT(feed(&health, HEALTH_FAIL_WINDOWS - 1, 0), 0);
    CHECK_EQ_INT(health.reason, HEALTH_OK);
    CHECK_EQ_INT(feed(&health, 1, 0), 1);
    CHECK_EQ_INT(health.reason, HEALTH_LOW);
    CHECK_EQ_INT(feed(&health, 100, 0), 0);
}

static void test_one_good_window_restarts_the_count(void){
    sector_health_t health;
    health_sector_init(&health);
    feed(&health, HEALTH_FAIL_WINDOWS - 1, 4095);
    feed(&health, 1, GOOD);
    feed(&health, HEALTH_FAIL_WINDOWS - 1, 4095);
    CHECK_EQ_INT(health.reason, HEALTH_OK);
}

static void test_it_recovers_after_exactly_enough_good_windows(void){
    sector_health_t health;
    health_sector_init(&health);
    feed(&health, HEALTH_FAIL_WINDOWS, 0);
    CHECK_EQ_INT(feed(&health, HEALTH_RECOVER_WINDOWS - 1, GOOD), 0);
    CHECK_EQ_INT(health.reason, HEALTH_LOW);
    CHECK_EQ_INT(feed(&health, 1, GOOD), 1);
    CHECK_EQ_INT(health.reason, HEALTH_OK);
}

static void test_a_flat_reading_fails(void){
    sector_health_t health;
    health_sector_init(&health);
    for(int i = 0; i < HEALTH_FAIL_WINDOWS; i++){
        health_sector_update(&health, 1500, 1);
    }
    CHECK_EQ_INT(health.reason, HEALTH_FLAT);
}

int main(void){
    test_reason_names();
    test_classify();
    test_it_fails_after_exactly_enough_bad_windows();
    test_one_good_window_restarts_the_count();
    test_it_recovers_after_exactly_enough_good_windows();
    test_a_flat_reading_fails();
    return harness_exit();
}
