#include "../harness.h"
#include "../../core/record.h"

#include <stdint.h>
#include <string.h>

static const detect_window_t sample = { .t_ms = 1200, .n_blocks = 10, .front_mean = 2000, .back_mean = 856, .front_gap_permille = 500, .back_gap_permille = 1000, .front_quiet = 857, .back_quiet = 858, .front_flat = 0, .back_flat = 1 };
#define SAMPLE_LINE "1200,2000,856,500,1000,857,858,10,0,1"

static void test_every_field_in_order(void){
    char buf[RECORD_MAX_LEN] = "";
    CHECK_EQ_INT(record_format(&sample, buf, sizeof(buf)), strlen(SAMPLE_LINE));
    CHECK(strcmp(buf, SAMPLE_LINE) == 0);
}

static void test_a_dropped_window_keeps_its_time(void){
    char buf[RECORD_MAX_LEN] = "";
    detect_window_t dropped = { .t_ms = 300 };
    record_format(&dropped, buf, sizeof(buf));
    CHECK(strcmp(buf, "300,0,0,0,0,0,0,0,0,0") == 0);
}

static void test_the_largest_values_fit(void){
    char buf[RECORD_MAX_LEN] = "";
    detect_window_t big = { UINT32_MAX, UINT32_MAX, UINT16_MAX, UINT16_MAX, UINT16_MAX, UINT16_MAX, UINT16_MAX, UINT16_MAX, 1, 1, 0, 0 };
    size_t n = record_format(&big, buf, sizeof(buf));
    CHECK(n > 0 && n < RECORD_MAX_LEN);
}

static void test_a_small_buffer_is_refused(void){
    char buf[RECORD_MAX_LEN];
    CHECK_EQ_INT(record_format(&sample, buf, strlen(SAMPLE_LINE) + 1), strlen(SAMPLE_LINE));
    CHECK_EQ_INT(record_format(&sample, buf, strlen(SAMPLE_LINE)), 0);
    CHECK_EQ_INT(record_format(&sample, buf, 0), 0);
}

int main(void){
    test_every_field_in_order();
    test_a_dropped_window_keeps_its_time();
    test_the_largest_values_fit();
    test_a_small_buffer_is_refused();
    return harness_exit();
}
