#ifndef LOGFMT_H
#define LOGFMT_H

#include "detect.h"

#include <stddef.h>
#include <stdint.h>

#define LOG_SLOT_SIZE 32

typedef enum {
    LOG_BOOT = 1,
    LOG_EVENT,
    LOG_STATUS,
    LOG_WINDOW
} log_type_t;

typedef enum { LOG_AREA_EVENTS = 0, LOG_AREA_WINDOWS, LOG_AREA_COUNT } log_area_id_t;

typedef enum { BOOT_POWER_ON = 0, BOOT_WATCHDOG, BOOT_AFTER_ERASE } boot_reason_t;

typedef enum {
    EVENT_TIER = 0, // value = new tier
    EVENT_RF_FRONT, // value = health reason, 0 = recovered
    EVENT_RF_BACK,
    EVENT_IMU_CALIBRATED,
    EVENT_IMU_LOST,
    EVENT_IMU_BACK
} event_code_t;

typedef struct {
    uint32_t t_ms;
    uint32_t blocks;
    uint32_t lost;
    uint32_t overflows;
    uint32_t worst_us;
} log_status_t;

uint16_t log_crc16(const uint8_t *data, size_t n);

void log_make_boot(uint8_t slot[LOG_SLOT_SIZE], boot_reason_t reason, uint32_t boot_number);
void log_make_event(uint8_t slot[LOG_SLOT_SIZE], uint32_t t_ms, event_code_t code, uint32_t value);
void log_make_status(uint8_t slot[LOG_SLOT_SIZE], const log_status_t *status);
void log_make_window(uint8_t slot[LOG_SLOT_SIZE], const detect_window_t *window);

int log_check(const uint8_t slot[LOG_SLOT_SIZE]);
size_t log_text(const uint8_t slot[LOG_SLOT_SIZE], char *buf, size_t size);

typedef struct {
    const uint8_t *base;
    uint32_t slots;
    uint32_t next;
} log_area_t;

void log_area_open(log_area_t *area, const uint8_t *base, uint32_t slots);

int32_t log_area_claim(log_area_t *area);

#endif