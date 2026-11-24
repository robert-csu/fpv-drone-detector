#include "calib.h"
#include "config.h"

int32_t adc_to_dbm10(uint32_t adc_counts){
    adc_counts = (adc_counts > ADC_MAX_COUNTS) ? ADC_MAX_COUNTS : adc_counts;
    int32_t dbm10 = (int32_t)((adc_counts * CAL_DBM10_PER_COUNT_NUM + CAL_DBM10_PER_COUNT_DEN / 2) / CAL_DBM10_PER_COUNT_DEN) + CAL_DBM10_OFFSET;
    return dbm10;
}