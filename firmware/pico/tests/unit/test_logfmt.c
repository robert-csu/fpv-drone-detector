#include "../harness.h"
#include "../rng.h"
#include "../../core/logfmt.h"
#include "../../core/record.h"

#include <string.h>

static const detect_window_t sample = { .t_ms = 123456, .n_blocks = 10, .front_mean = 2000, .back_mean = 856, .front_gap_permille = 500, .back_gap_permille = 1000, .front_quiet = 857, .back_quiet = 858, .back_flat = 1 };

static void test_crc_matches_the_published_value(void){
    CHECK_EQ_INT(log_crc16((const uint8_t *)"123456789", 9), 0x29B1);
}

static void check_text(const uint8_t *slot, const char *expected){
    char buf[128] = "";
    CHECK_EQ_INT(log_text(slot, buf, sizeof(buf)), strlen(expected));
    CHECK(strcmp(buf, expected) == 0);
}

static void test_each_type_reads_back(void){
    uint8_t slot[LOG_SLOT_SIZE];
    log_make_boot(slot, BOOT_WATCHDOG, 7);
    check_text(slot, "# BOOT number=7 reason=watchdog");
    log_make_event(slot, 5000, EVENT_TIER, 3);
    check_text(slot, "# EVENT t=5000 tier=3");
    log_status_t status = { 3600000, 360000, 2, 1, 4100 };
    log_make_status(slot, &status);
    check_text(slot, "# STATUS t=3600000 blocks=360000 lost=2 overflows=1 worst_us=4100");
}

static void test_a_window_comes_back_as_the_same_record(void){
    uint8_t slot[LOG_SLOT_SIZE];
    char expected[RECORD_MAX_LEN];
    record_format(&sample, expected, sizeof(expected));
    log_make_window(slot, &sample);
    check_text(slot, expected);
}

static void test_empty_good_and_damaged(void){
    uint8_t slot[LOG_SLOT_SIZE];
    memset(slot, 0xFF, sizeof(slot));
    CHECK_EQ_INT(log_check(slot), 0);
    log_make_window(slot, &sample);
    CHECK_EQ_INT(log_check(slot), 1);
    for(int bit = 0; bit < LOG_SLOT_SIZE * 8; bit++){ // every single-bit error is caught
        slot[bit / 8] ^= (uint8_t)(1 << (bit % 8));
        CHECK_EQ_INT(log_check(slot), -1);
        slot[bit / 8] ^= (uint8_t)(1 << (bit % 8));
    }
}

static void test_a_power_cut_part_way_through_a_write(void){
    uint8_t whole[LOG_SLOT_SIZE], torn[LOG_SLOT_SIZE];
    log_make_window(whole, &sample);
    for(int written = 1; written < LOG_SLOT_SIZE - 1; written++){
        memset(torn, 0xFF, sizeof(torn));
        memcpy(torn, whole, (size_t)written);
        CHECK_EQ_INT(log_check(torn), -1);
        char buf[128];
        CHECK_EQ_INT(log_text(torn, buf, sizeof(buf)), 0);
    }
}

static void test_garbage_is_refused(void){
    uint8_t slot[LOG_SLOT_SIZE];
    uint32_t accepted = 0;
    for(int i = 0; i < 100000; i++){
        for(int k = 0; k < LOG_SLOT_SIZE; k++){
            slot[k] = (uint8_t)rng();
        }
        accepted += log_check(slot) == 1;
    }
    CHECK(accepted < 5);
}

#define SLOTS 8
static uint8_t area_bytes[SLOTS * LOG_SLOT_SIZE];

static void write_at(int32_t index, uint32_t t_ms){
    log_make_event(area_bytes + (size_t)index * LOG_SLOT_SIZE, t_ms, EVENT_TIER, 1);
}

static void test_the_area_fills_and_stops(void){
    log_area_t area;
    memset(area_bytes, 0xFF, sizeof(area_bytes));
    log_area_open(&area, area_bytes, SLOTS);
    for(int i = 0; i < SLOTS; i++){
        int32_t at = log_area_claim(&area);
        CHECK_EQ_INT(at, i);
        write_at(at, 1);
    }
    CHECK_EQ_INT(log_area_claim(&area), -1); // full: the oldest entries are kept
    log_area_open(&area, area_bytes, SLOTS);
    CHECK_EQ_INT(log_area_claim(&area), -1);
}

static void test_after_a_restart_it_appends_past_what_is_there(void){
    log_area_t area;
    memset(area_bytes, 0xFF, sizeof(area_bytes));
    write_at(0, 1);
    write_at(1, 2);
    area_bytes[2 * LOG_SLOT_SIZE] = LOG_EVENT; // torn third entry
    log_area_open(&area, area_bytes, SLOTS);
    CHECK_EQ_INT(log_area_claim(&area), 3);
}

int main(void){
    test_crc_matches_the_published_value();
    test_each_type_reads_back();
    test_a_window_comes_back_as_the_same_record();
    test_empty_good_and_damaged();
    test_a_power_cut_part_way_through_a_write();
    test_garbage_is_refused();
    test_the_area_fills_and_stops();
    test_after_a_restart_it_appends_past_what_is_there();
    return harness_exit();
}
