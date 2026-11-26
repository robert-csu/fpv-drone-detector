#include "flash_log.h"

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

#include <string.h>

#define EVENT_BYTES (128u * 1024u)
#define WINDOW_BYTES (1024u * 1024u)
#define EVENT_OFFSET (PICO_FLASH_SIZE_BYTES - EVENT_BYTES)
#define WINDOW_OFFSET (EVENT_OFFSET - WINDOW_BYTES)

static const uint32_t offsets[LOG_AREA_COUNT] = { EVENT_OFFSET, WINDOW_OFFSET };
static const uint32_t sizes[LOG_AREA_COUNT] = { EVENT_BYTES, WINDOW_BYTES };
static log_area_t areas[LOG_AREA_COUNT];

void flash_log_open(void){
    for(int i = 0; i < LOG_AREA_COUNT; i++){
        log_area_open(&areas[i], (const uint8_t *)(XIP_BASE + offsets[i]), sizes[i] / LOG_SLOT_SIZE);
    }
}

int flash_log_append(log_area_id_t id, const uint8_t slot[LOG_SLOT_SIZE]){
    int32_t index = log_area_claim(&areas[id]);
    if(index < 0){
        return 0;
    }
    uint32_t at = offsets[id] + (uint32_t)index * LOG_SLOT_SIZE;
    uint32_t in_page = at % FLASH_PAGE_SIZE;

    static uint8_t page[FLASH_PAGE_SIZE];
    memset(page, 0xFF, sizeof(page));
    memcpy(page + in_page, slot, LOG_SLOT_SIZE);

    uint32_t saved = save_and_disable_interrupts();
    flash_range_program(at - in_page, page, FLASH_PAGE_SIZE);
    restore_interrupts(saved);
    return 1;
}

const log_area_t *flash_log_area(log_area_id_t id){
    return &areas[id];
}

void flash_log_erase(void){
    for(uint32_t at = WINDOW_OFFSET; at < PICO_FLASH_SIZE_BYTES; at += FLASH_SECTOR_SIZE){
        uint32_t saved = save_and_disable_interrupts();
        flash_range_erase(at, FLASH_SECTOR_SIZE);
        restore_interrupts(saved);
    }
    flash_log_open();
}