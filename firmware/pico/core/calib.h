#ifndef CALIB_H
#define CALIB_H

#include <stdint.h>

int32_t adc_to_dbm10(uint32_t adc_counts);

uint16_t dbm10_to_adc(int32_t dbm10);

#endif