#include "logfmt.h"
#include "record.h"

#include <stdio.h>
#include <string.h>

#define CRC_AT (LOG_SLOT_SIZE - 2)

uint16_t log_crc16(const uint8_t *data, size_t n){
    uint16_t crc = 0xFFFF;
    for(size_t i = 0; i < n; i++){
        crc = (uint16_t)(crc ^ (data[i] << 8));
        for(int bit = 0; bit < 8; bit++){
            crc = (uint16_t)((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
        }
    }
    return crc;
}

static void put16(uint8_t *p, uint16_t v){
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v){
    put16(p, (uint16_t)(v & 0xFFFF));
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint16_t get16(const uint8_t *p){
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t get32(const uint8_t *p){
    return (uint32_t)get16(p) | ((uint32_t)get16(p + 2) << 16);
}

static void start_slot(uint8_t *slot, log_type_t type){
    memset(slot, 0, LOG_SLOT_SIZE);
    slot[0] = (uint8_t)type;
}

static void finish_slot(uint8_t *slot){
    put16(slot + CRC_AT, log_crc16(slot, CRC_AT));
}

void log_make_boot(uint8_t slot[LOG_SLOT_SIZE], boot_reason_t reason, uint32_t boot_number){
    start_slot(slot, LOG_BOOT);
    put32(slot + 1, (uint32_t)reason);
    put32(slot + 5, boot_number);
    finish_slot(slot);
}

void log_make_event(uint8_t slot[LOG_SLOT_SIZE], uint32_t t_ms, event_code_t code, uint32_t value){
    start_slot(slot, LOG_EVENT);
    put32(slot + 1, t_ms);
    put32(slot + 5, (uint32_t)code);
    put32(slot + 9, value);
    finish_slot(slot);
}

void log_make_status(uint8_t slot[LOG_SLOT_SIZE], const log_status_t *status){
    start_slot(slot, LOG_STATUS);
    put32(slot + 1, status->t_ms);
    put32(slot + 5, status->blocks);
    put32(slot + 9, status->lost);
    put32(slot + 13, status->overflows);
    put32(slot + 17, status->worst_us);
    finish_slot(slot);
}

void log_make_window(uint8_t slot[LOG_SLOT_SIZE], const detect_window_t *window){
    start_slot(slot, LOG_WINDOW);
    put32(slot + 1, window->t_ms);
    put16(slot + 5, window->front_mean);
    put16(slot + 7, window->back_mean);
    put16(slot + 9, window->front_gap_permille);
    put16(slot + 11, window->back_gap_permille);
    put16(slot + 13, window->front_quiet);
    put16(slot + 15, window->back_quiet);
    slot[17] = (uint8_t)window->n_blocks;
    slot[18] = (uint8_t)window->front_flat;
    slot[19] = (uint8_t)window->back_flat;
    finish_slot(slot);
}

int log_check(const uint8_t slot[LOG_SLOT_SIZE]){
    int empty = 1;
    for(int i = 0; i < LOG_SLOT_SIZE; i++){
        if(slot[i] != 0xFF){
            empty = 0;
            break;
        }
    }
    if(empty){
        return 0;
    }
    if(get16(slot + CRC_AT) != log_crc16(slot, CRC_AT) || slot[0] < LOG_BOOT || slot[0] > LOG_WINDOW){
        return -1;
    }
    return 1;
}

static const char *boot_name(uint32_t reason){
    static const char *const names[] = { "power-on", "watchdog", "after-erase" };
    return reason <= BOOT_AFTER_ERASE ? names[reason] : "unknown";
}

static const char *event_name(uint32_t code){
    static const char *const names[] = { "tier", "rf-front", "rf-back", "imu-calibrated", "imu-lost", "imu-back" };
    return code <= EVENT_IMU_BACK ? names[code] : "unknown";
}

size_t log_text(const uint8_t slot[LOG_SLOT_SIZE], char *buf, size_t size){
    if(log_check(slot) != 1){
        return 0;
    }
    int n = 0;
    if(slot[0] == LOG_WINDOW){
        detect_window_t window = { .t_ms = get32(slot + 1), .front_mean = get16(slot + 5), .back_mean = get16(slot + 7),
            .front_gap_permille = get16(slot + 9), .back_gap_permille = get16(slot + 11), .front_quiet = get16(slot + 13),
            .back_quiet = get16(slot + 15), .n_blocks = slot[17], .front_flat = slot[18], .back_flat = slot[19] };
        return record_format(&window, buf, size);
    }
    if(slot[0] == LOG_BOOT){
        n = snprintf(buf, size, "# BOOT number=%lu reason=%s", (unsigned long)get32(slot + 5), boot_name(get32(slot + 1)));
    }
    else if(slot[0] == LOG_EVENT){
        n = snprintf(buf, size, "# EVENT t=%lu %s=%lu", (unsigned long)get32(slot + 1), event_name(get32(slot + 5)), (unsigned long)get32(slot + 9));
    }
    else{
        n = snprintf(buf, size, "# STATUS t=%lu blocks=%lu lost=%lu overflows=%lu worst_us=%lu", (unsigned long)get32(slot + 1),
            (unsigned long)get32(slot + 5), (unsigned long)get32(slot + 9), (unsigned long)get32(slot + 13), (unsigned long)get32(slot + 17));
    }
    return (n < 0 || (size_t)n >= size) ? 0 : (size_t)n;
}

void log_area_open(log_area_t *area, const uint8_t *base, uint32_t slots){
    area->base = base;
    area->slots = slots;
    area->next = slots;
    for(uint32_t i = 0; i < slots; i++){
        if(log_check(base + (size_t)i * LOG_SLOT_SIZE) == 0){
            area->next = i;
            break;
        }
    }
}

int32_t log_area_claim(log_area_t *area){
    if(area->next >= area->slots){
        return -1;
    }
    return (int32_t)area->next++;
}