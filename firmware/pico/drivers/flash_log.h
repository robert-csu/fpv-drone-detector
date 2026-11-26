#ifndef FLASH_LOG_H
#define FLASH_LOG_H

#include "../core/logfmt.h"

#include <stdint.h>

typedef enum { LOG_AREA_EVENTS = 0, LOG_AREA_WINDOWS, LOG_AREA_COUNT } log_area_id_t;

void flash_log_open(void);

int flash_log_append(log_area_id_t id, const uint8_t slot[LOG_SLOT_SIZE]);

const log_area_t *flash_log_area(log_area_id_t id);

void flash_log_erase(void);

#endif