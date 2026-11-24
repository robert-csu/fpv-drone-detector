#include "../harness.h"
#include "../../core/features.h"
#include "../../core/config.h"

static void check_mean(const uint16_t *block_means, size_t n_blocks, uint16_t expected_mean) {
    CHECK_EQ_INT(window_mean(block_means, n_blocks), expected_mean);
}

static void test_equal_blocks(void){
    uint16_t m[WINDOW_BLOCKS];
    for (size_t i = 0; i < WINDOW_BLOCKS; i++) m[i] = 100;
    check_mean(m, WINDOW_BLOCKS, 100);
}

static void test_mixed(void){
    uint16_t m[2] = { 0, 100 };
    check_mean(m, 2, 50);
}

static void test_rounds_half_up(void){
    uint16_t m[2] = { 1, 2 };
    check_mean(m, 2, 2); // 1.5 rounds up
}

static void test_single_block(void){
    uint16_t m[1] = { 1234 };
    check_mean(m, 1, 1234);
}

static void test_no_blocks(void){
    check_mean(NULL, 0, 0); // no crash, no divide by zero
}

static void test_extremes(void){
    uint16_t m[WINDOW_BLOCKS];
    for (size_t i = 0; i < WINDOW_BLOCKS; i++) m[i] = 4095;
    check_mean(m, WINDOW_BLOCKS, 4095);
}

static void test_varied_window(void){
    uint16_t m[WINDOW_BLOCKS] = { 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000 };
    check_mean(m, WINDOW_BLOCKS, 550);   /* sum 5500 / 10 */
}

int main(void)
{
    test_equal_blocks();
    test_mixed();
    test_rounds_half_up();
    test_single_block();
    test_no_blocks();
    test_extremes();
    test_varied_window();
    return harness_exit();
}