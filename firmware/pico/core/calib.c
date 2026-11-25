#include "calib.h"
#include "config.h"

int32_t adc_to_dbm10(uint32_t adc_counts){
    adc_counts = (adc_counts > ADC_MAX_COUNTS) ? ADC_MAX_COUNTS : adc_counts;
    int32_t dbm10 = (int32_t)((adc_counts * CAL_DBM10_PER_COUNT_NUM + CAL_DBM10_PER_COUNT_DEN / 2) / CAL_DBM10_PER_COUNT_DEN) + CAL_DBM10_OFFSET;
    return dbm10;
}

uint16_t dbm10_to_adc(int32_t dbm10){
    int32_t above_offset = dbm10 - CAL_DBM10_OFFSET;
    if(above_offset <= 0){
        return 0;
    }
    uint64_t counts = ((uint64_t)above_offset * CAL_DBM10_PER_COUNT_DEN + CAL_DBM10_PER_COUNT_NUM / 2) / CAL_DBM10_PER_COUNT_NUM;
    return (uint16_t)(counts > ADC_MAX_COUNTS ? ADC_MAX_COUNTS : counts);
}
