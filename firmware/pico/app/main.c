#include "pico/stdlib.h"

#include "../core/ad8317.h"
#include "../core/app.h"
#include "../core/window.h"
#include "../drivers/alert_out.h"
#include "../drivers/flash_log.h"
#include "../drivers/imu_i2c.h"
#include "../drivers/rf_adc.h"

#include "hardware/watchdog.h"

#include <stdio.h>
#include <string.h>

#define STATUS_EVERY_BLOCKS 1000u
#define ERASE_REQUEST 0x45524153u

static app_t app;
static window_builder_t builder;
static uint16_t front[BLOCK_SAMPLES];
static uint16_t back[BLOCK_SAMPLES];
#ifdef FPV_BACKUP
static uint16_t module_table[ADC_MAX_COUNTS + 1];
#endif

static void print_line(void *context, const char *line){
    (void)context;
    puts(line);
}

static void store_entry(void *context, log_area_id_t area, const uint8_t slot[LOG_SLOT_SIZE]){
    (void)context;
    flash_log_append(area, slot);
}

static uint32_t boot_count(void){
    const log_area_t *area = flash_log_area(LOG_AREA_EVENTS);
    uint32_t boots = 0;
    for(uint32_t i = 0; i < area->next; i++){
        const uint8_t *slot = area->base + i * LOG_SLOT_SIZE;
        boots += slot[0] == LOG_BOOT && log_check(slot) == 1;
    }
    return boots;
}

static void dump(void){
    for(int id = 0; id < LOG_AREA_COUNT; id++){
        const log_area_t *area = flash_log_area((log_area_id_t)id);
        printf("# DUMP area=%d entries=%lu of %lu\n", id, (unsigned long)area->next, (unsigned long)area->slots);
        for(uint32_t i = 0; i < area->next; i++){
            char line[128];
            if(log_text(area->base + i * LOG_SLOT_SIZE, line, sizeof(line)) > 0){
                puts(line);
            }
            else{
                printf("# DAMAGED entry %lu\n", (unsigned long)i);
            }
            watchdog_update();
        }
    }
    puts("# DUMP end");
}

static void start_app(void){
    boot_reason_t reason = watchdog_enable_caused_reboot() ? BOOT_WATCHDOG : BOOT_POWER_ON;
    flash_log_open();
    if(watchdog_hw->scratch[0] == ERASE_REQUEST){
        watchdog_hw->scratch[0] = 0;
        flash_log_erase();
        reason = BOOT_AFTER_ERASE;
    }
    const app_hooks_t hooks = { print_line, store_entry, NULL };
    app_init(&app, hooks, reason, boot_count() + 1);
#ifdef FPV_BACKUP
    app.backup = 1;
    ad8317_build_table(module_table);
    puts("# BACKUP build: one AD8317 module on GPIO26");
#endif
}

static void handle_usb(uint32_t now_ms){
    int typed = getchar_timeout_us(0);
    if(typed == PICO_ERROR_TIMEOUT){
        return;
    }
    command_t command = app_command(&app, typed, now_ms);
    if(command == COMMAND_DUMP){
        dump();
    }
    else if(command == COMMAND_ERASE){
        watchdog_hw->scratch[0] = ERASE_REQUEST;
        watchdog_reboot(0, 0, 10);
        while(1){
            tight_loop_contents();
        }
    }
}

int main(void){
    stdio_init_all();
    alert_out_init();
    imu_i2c_init();
    window_builder_init(&builder);
    start_app();
    rf_adc_start();
    watchdog_enable(SOAK_WATCHDOG_MS, true);

    uint32_t blocks = 0;
    log_status_t counters = { 0, 0, 0, 0, 0 };
    while(1){
        watchdog_update();
        uint32_t lost = 0;
        const uint16_t *raw = rf_adc_wait(&lost);
        uint32_t started = time_us_32();
        uint32_t now_ms = to_ms_since_boot(get_absolute_time());
        if(lost > 0){
            counters.lost += lost;
            window_builder_drop(&builder);
        }
        window_split(raw, BLOCK_SAMPLES, front, back);
#ifdef FPV_BACKUP
        ad8317_convert(module_table, front, BLOCK_SAMPLES);
        memset(back, 0, sizeof(back));
#endif

        imu_sample_t sample = { 0, 0, 0, 0, 0, 0 };
        int read_ok = imu_i2c_read(&sample);
        if(app_imu(&app, read_ok, &sample, now_ms)){
            imu_i2c_init();
        }

        detect_window_t window;
        if(window_builder_add(&builder, front, back, detect_duty_threshold(&app.detect.front), detect_duty_threshold(&app.detect.back), now_ms, &window)){
            counters.blocks = blocks;
            app_window(&app, &window, &counters);
        }

        outputs_t out = app_outputs(&app, now_ms);
        alert_out_set(out.motor, out.beeper);
        handle_usb(now_ms);

        uint32_t took = time_us_32() - started;
        if(took > counters.worst_us){
            counters.worst_us = took;
        }
        if(rf_adc_overflowed()){
            counters.overflows++;
            window_builder_drop(&builder);
            rf_adc_restart();
        }
        if(++blocks % STATUS_EVERY_BLOCKS == 0){
            printf("# blocks=%lu lost=%lu overflows=%lu worst_us=%lu state=%s\n",
                (unsigned long)blocks, (unsigned long)counters.lost, (unsigned long)counters.overflows,
                (unsigned long)counters.worst_us, detect_state_name(app.detect.state));
        }
    }
}
