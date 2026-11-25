#include "pico/stdlib.h"

#include "../core/detect.h"
#include "../core/record.h"
#include "../core/window.h"
#include "../drivers/rf_adc.h"

#include <stdio.h>

#define STATUS_EVERY_BLOCKS 1000u // 10 s

static detect_t detect;
static window_builder_t builder;
static uint16_t front[BLOCK_SAMPLES];
static uint16_t back[BLOCK_SAMPLES];

int main(void){
    stdio_init_all();
    detect_init(&detect);
    window_builder_init(&builder);
    rf_adc_start();

    uint32_t blocks = 0, lost_total = 0, overflows = 0, worst_us = 0;
    while(1){
        uint32_t lost = 0;
        const uint16_t *raw = rf_adc_wait(&lost);
        uint32_t started = time_us_32();
        if(lost > 0){
            lost_total += lost;
            window_builder_drop(&builder);
        }
        window_split(raw, BLOCK_SAMPLES, front, back);

        detect_window_t window;
        if(window_builder_add(&builder, front, back, detect_duty_threshold(&detect.front), detect_duty_threshold(&detect.back), to_ms_since_boot(get_absolute_time()), &window)){
            detect_step(&detect, &window);
            char line[RECORD_MAX_LEN];
            if(record_format(&window, line, sizeof(line)) > 0){
                puts(line);
            }
        }

        uint32_t took = time_us_32() - started;
        if(took > worst_us){
            worst_us = took;
        }
        if(rf_adc_overflowed()){
            overflows++;
            window_builder_drop(&builder);
            rf_adc_restart();
        }
        if(++blocks % STATUS_EVERY_BLOCKS == 0){
            printf("# blocks=%lu lost=%lu overflows=%lu worst_us=%lu state=%s\n",
                (unsigned long)blocks, (unsigned long)lost_total, (unsigned long)overflows,
                (unsigned long)worst_us, detect_state_name(detect.state));
        }
    }
}