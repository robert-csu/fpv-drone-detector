#ifndef PATTERN_H
#define PATTERN_H

#include "alert.h"

#include <stdint.h>

#define FAULT_REPEAT_MS 600000u

typedef struct {
    int motor;
    int beeper;
} outputs_t;

outputs_t pattern_alert(alert_tier_t tier, uint32_t t_ms);

int pattern_fault_beep(uint32_t since_ms);

#endif