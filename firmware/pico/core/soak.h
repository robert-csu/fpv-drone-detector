#ifndef SOAK_H
#define SOAK_H

#include "config.h"

#include <stdint.h>

typedef struct {
    uint32_t alert_left; // full records still wanted for the current alert
    uint32_t status_at_ms; // when the next status entry is due
    int was_alerting;
    uint32_t typed; // letters of ERASE seen so far
} soak_t;

typedef enum { COMMAND_NONE = 0, COMMAND_DUMP, COMMAND_ERASE, COMMAND_MONITOR, COMMAND_TEST } command_t;

void soak_init(soak_t *soak);

int soak_keep_window(soak_t *soak, int tier, int walking);

int soak_status_due(soak_t *soak, uint32_t t_ms);

command_t soak_command(soak_t *soak, int c);

#endif