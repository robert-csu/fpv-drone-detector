#include "../harness.h"
#include "../../core/calib.h"
#include "../../core/config.h"

static long long round_to_ll(double x){
    return (long long)(x + (x >= 0.0 ? 0.5 : -0.5));
}

int main(void){
    for(uint32_t c = 0; c <= ADC_MAX_COUNTS; c++){
        double volts = (double)c * 3.3 / 4095.0;
        double dbm10 = (volts / 0.0309 - 74.7) * 10.0;
        CHECK_NEAR(adc_to_dbm10(c), round_to_ll(dbm10), 1);
    }

    return harness_exit();
}