#ifndef AD8317_H
#define AD8317_H

#include "config.h"

#include <stddef.h>
#include <stdint.h>

uint16_t ad8317_to_sensor_counts(uint16_t raw);

uint32_t ad8317_mv_from_counts(uint16_t counts);

void ad8317_build_table(uint16_t table[ADC_MAX_COUNTS + 1]);

void ad8317_convert(const uint16_t table[ADC_MAX_COUNTS + 1], uint16_t *samples, size_t n_samples);

#endif
