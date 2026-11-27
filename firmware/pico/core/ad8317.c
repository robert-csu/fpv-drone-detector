#include "ad8317.h"
#include "calib.h"

#define ADC_FULL_SCALE_MV 3300u

uint16_t ad8317_to_sensor_counts(uint16_t raw){
    uint32_t clamped = raw > ADC_MAX_COUNTS ? ADC_MAX_COUNTS : raw;
    int32_t mv = (int32_t)((clamped * ADC_FULL_SCALE_MV + ADC_MAX_COUNTS / 2) / ADC_MAX_COUNTS);
    if(mv < AD8317_DEAD_MV){
        return 0;
    }
    if(mv > AD8317_STUCK_MV){
        return ADC_MAX_COUNTS;
    }
    int32_t scaled = (AD8317_ZERO_DBM_MV - mv) * 10;
    int32_t dbm10 = (scaled + (scaled >= 0 ? AD8317_MV_PER_DB / 2 : -AD8317_MV_PER_DB / 2)) / AD8317_MV_PER_DB;
    uint16_t counts = dbm10_to_adc(dbm10);
    return counts < HEALTH_LOW_COUNTS ? HEALTH_LOW_COUNTS : counts;
}

uint32_t ad8317_mv_from_counts(uint16_t counts){
    int32_t mv = AD8317_ZERO_DBM_MV - adc_to_dbm10(counts) * AD8317_MV_PER_DB / 10;
    return mv < 0 ? 0u : (uint32_t)mv;
}

void ad8317_build_table(uint16_t table[ADC_MAX_COUNTS + 1]){
    for(uint32_t raw = 0; raw <= ADC_MAX_COUNTS; raw++){
        table[raw] = ad8317_to_sensor_counts((uint16_t)raw);
    }
}

void ad8317_convert(const uint16_t table[ADC_MAX_COUNTS + 1], uint16_t *samples, size_t n_samples){
    for(size_t i = 0; i < n_samples; i++){
        samples[i] = table[samples[i] > ADC_MAX_COUNTS ? ADC_MAX_COUNTS : samples[i]];
    }
}
