#include "../harness.h"
#include "../../core/trend.h"
#include "../../core/config.h"

static void check_slope(const int16_t *data, size_t n, int32_t expected, int32_t tolerance){
    int32_t slope = 0x5A5A5A5A; // junk value so we know it changed
    CHECK_EQ_INT(ls_slope_mdb_per_s(data, n, &slope), 1);
    CHECK_NEAR(slope, expected, tolerance);
}

static void test_constant(void){
    int16_t data[5] = { 5, 5, 5, 5, 5 };
    check_slope(data, 5, 0, 0);
}

static void test_ramp_plus_1(void){
    int16_t data[10];
    for(size_t i = 0; i < 10; i++){
        data[i] = (int16_t)i;
    }
    check_slope(data, 10, 1000, 0);
}

static void test_ramp_plus_5(void){
    int16_t data[10];
    for(size_t i = 0; i < 10; i++){
        data[i] = (int16_t)(5 * i);
    }
    check_slope(data, 10, 5000, 0);
}

static void test_falling_ramp(void){
    int16_t data[10];
    for(size_t i = 0; i < 10; i++){
        data[i] = (int16_t)(-3 * (int)i);
    }
    check_slope(data, 10, -3000, 0);
}

static void test_two_points(void){
    int16_t data[2] = { 0, 10 };
    check_slope(data, 2, 10000, 0);
}

static void test_non_integer_slope(void){
    int16_t data[6] = { 0, 0, 1, 1, 2, 2 };
    check_slope(data, 6, 457, 1);
}

static void test_full_size_ramp(void){
    int16_t data[SLOPE_WINDOWS];
    for(size_t i = 0; i < SLOPE_WINDOWS; i++){
        data[i] = (int16_t)(-700 + 20 * (int)i);
    }
    check_slope(data, SLOPE_WINDOWS, 20000, 0);
}

static void test_shift_invariance(void){
    int16_t a[10], b[10];
    for (size_t i = 0; i < 10; i++){
        a[i] = (int16_t)i;
        b[i] = (int16_t)(i + 300);
    }
    check_slope(a, 10, 1000, 0);
    check_slope(b, 10, 1000, 0);
}

static void test_scaling(void){
    int16_t data[10];
    for (size_t i = 0; i < 10; i++){
        data[i] = (int16_t)(i * 2);
    }
    check_slope(data, 10, 2000, 0);
}

static void test_not_enough_points(void){
    int16_t data[1] = { 7 };
    int32_t slope = 1234;
    CHECK_EQ_INT(ls_slope_mdb_per_s(data, 1, &slope), 0);
    CHECK_EQ_INT(slope, 1234);
    CHECK_EQ_INT(ls_slope_mdb_per_s(NULL, 0, &slope), 0);
    CHECK_EQ_INT(slope, 1234);
}

static void test_null_pointers_are_rejected(void){
    int16_t y[2] = { 0, 10 };
    int32_t s = 1234;
    CHECK_EQ_INT(ls_slope_mdb_per_s(NULL, 2, &s), 0);
    CHECK_EQ_INT(ls_slope_mdb_per_s(y, 2, NULL), 0);
    CHECK_EQ_INT(s, 1234);
}


int main(void){
    test_constant();
    test_ramp_plus_1();
    test_ramp_plus_5();
    test_falling_ramp();
    test_two_points();
    test_non_integer_slope();
    test_full_size_ramp();
    test_shift_invariance();
    test_scaling();
    test_not_enough_points();
    test_null_pointers_are_rejected();
    return harness_exit();
}