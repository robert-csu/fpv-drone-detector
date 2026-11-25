#ifndef RF_ADC_H
#define RF_ADC_H

#include <stdint.h>

void rf_adc_start(void);

const uint16_t *rf_adc_wait(uint32_t *lost);

int rf_adc_overflowed(void);

void rf_adc_restart(void);

#endif