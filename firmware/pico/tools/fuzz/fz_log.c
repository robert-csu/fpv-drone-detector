#include "logfmt.h"
#include "soak.h"
#include <assert.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size){
    uint8_t slot[LOG_SLOT_SIZE];
    for(size_t at = 0; at + LOG_SLOT_SIZE <= size; at += LOG_SLOT_SIZE){
        memcpy(slot, data + at, LOG_SLOT_SIZE);
        if(slot[LOG_SLOT_SIZE - 1] & 1){
            uint16_t crc = log_crc16(slot, LOG_SLOT_SIZE - 2);
            slot[LOG_SLOT_SIZE - 2] = (uint8_t)crc; slot[LOG_SLOT_SIZE - 1] = (uint8_t)(crc >> 8);
        }
        char line[128];
        size_t cap = 1 + slot[1] % sizeof(line);
        size_t n = log_text(slot, line, cap);
        assert(n < cap);
    }
    log_area_t area;
    log_area_open(&area, data, (uint32_t)(size / LOG_SLOT_SIZE));
    assert(area.next <= area.slots);
    log_area_claim(&area);
    soak_t s; soak_init(&s);
    for(size_t i = 0; i < size; i++) soak_command(&s, data[i]);
    return 0;
}
