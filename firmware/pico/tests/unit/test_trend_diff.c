#include "../harness.h"
#include "../rng.h"
#include "../../core/trend.h"

#define MAX_N 100

// Reference implementation for calculating slope in millidecibels per second
static double ref_slope_mdb_per_s(const int16_t *data, size_t n) {
    double xm = ((double)n - 1.0) / 2.0, ym = 0.0;
    for (size_t i = 0; i < n; i++) ym += (double)data[i];
    ym /= (double)n;
    double sxy = 0.0, sxx = 0.0;
    for (size_t i = 0; i < n; i++) {
        double dx = (double)i - xm;
        sxy += dx * ((double)data[i] - ym);
        sxx += dx * dx;
    }
    return 1000.0 * sxy / sxx;
}

// Compare the results of the reference implementation and the tested function
static void compare(const int16_t *data, size_t n) {
    int32_t got = 0;
    double want = ref_slope_mdb_per_s(data, n);
    CHECK_EQ_INT(ls_slope_mdb_per_s(data, n, &got), 1);
    double err = (double)got - want;
    if (err < 0.0) err = -err;
    CHECK(err <= 0.5 + 1e-6);
}

int main(void){
    int16_t data[MAX_N];

    // realist levels
    for (int iter = 0; iter < 20000; iter++) {
        size_t n = 2 + (size_t)(rng() % (MAX_N - 1));
        for (size_t i = 0; i < n; i++) data[i] = (int16_t)((int)(rng() % 1069) - 747);
        compare(data, n);
    }

    // noisy straight lines
    for (int iter = 0; iter < 20000; iter++) {
        size_t n = 2 + (size_t)(rng() % (MAX_N - 1));
        int slope = (int)(rng() % 41) - 20;
        for (size_t i = 0; i < n; i++) data[i] = (int16_t)(-300 + slope * (int)i + (int)(rng() % 7) - 3);
        compare(data, n);
    }

    // the full int16 range
    for (int iter = 0; iter < 20000; iter++) {
        size_t n = 2 + (size_t)(rng() % (MAX_N - 1));
        for (size_t i = 0; i < n; i++) data[i] = (int16_t)rng();
        compare(data, n);
    }

    return harness_exit();
}