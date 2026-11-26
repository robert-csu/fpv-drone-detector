#include "pico/stdlib.h"

#include "../core/alert.h"
#include "../core/detect.h"
#include "../core/fusion.h"
#include "../core/health.h"
#include "../core/imu_feat.h"
#include "../core/imu_health.h"
#include "../core/logfmt.h"
#include "../core/pattern.h"
#include "../core/record.h"
#include "../core/soak.h"
#include "../core/window.h"
#include "../drivers/alert_out.h"
#include "../drivers/flash_log.h"
#include "../drivers/imu_i2c.h"
#include "../drivers/rf_adc.h"

#include "hardware/watchdog.h"

#include <stdio.h>

#define STATUS_EVERY_BLOCKS 1000u
#define ERASE_REQUEST 0x45524153u

static detect_t detect;
static health_t health;
static alert_t alert;
static fusion_t fusion;
static imu_cal_t imu_cal;
static imu_feat_t imu_feat;
static imu_health_t imu_health;
static soak_t soak;
static window_builder_t builder;
static uint16_t front[BLOCK_SAMPLES];
static uint16_t back[BLOCK_SAMPLES];

static void keep(log_area_id_t area, const uint8_t slot[LOG_SLOT_SIZE]){
    char line[128];
    if(log_text(slot, line, sizeof(line)) > 0){
        puts(line);
    }
    flash_log_append(area, slot);
}

static void event(uint32_t t_ms, event_code_t code, uint32_t value){
    uint8_t slot[LOG_SLOT_SIZE];
    log_make_event(slot, t_ms, code, value);
    keep(LOG_AREA_EVENTS, slot);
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

static void start_log(void){
    boot_reason_t reason = watchdog_enable_caused_reboot() ? BOOT_WATCHDOG : BOOT_POWER_ON;
    flash_log_open();
    if(watchdog_hw->scratch[0] == ERASE_REQUEST){
        watchdog_hw->scratch[0] = 0;
        flash_log_erase();
        reason = BOOT_AFTER_ERASE;
    }
    uint8_t slot[LOG_SLOT_SIZE];
    log_make_boot(slot, reason, boot_count() + 1);
    keep(LOG_AREA_EVENTS, slot);
}

static void handle_usb(void){
    int typed = getchar_timeout_us(0);
    if(typed == PICO_ERROR_TIMEOUT){
        return;
    }
    command_t command = soak_command(&soak, typed);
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
    health_init(&health);
    detect_init(&detect);
    window_builder_init(&builder);
    alert_init(&alert);
    alert_out_init();
    fusion_init(&fusion);
    imu_cal_init(&imu_cal);
    imu_health_init(&imu_health);
    imu_i2c_init();
    soak_init(&soak);
    start_log();
    int imu_ready = 0;
    int motor_on = 0;
    int turned = 0;
    rf_adc_start();
    watchdog_enable(SOAK_WATCHDOG_MS, true);

    uint32_t blocks = 0, lost_total = 0, overflows = 0, worst_us = 0;
    alert_tier_t tier = TIER_NONE;
    int faulty = 0;
    int imu_lost = 0;
    uint32_t fault_since = 0;
    while(1){
        watchdog_update();
        uint32_t lost = 0;
        const uint16_t *raw = rf_adc_wait(&lost);
        uint32_t started = time_us_32();
        if(lost > 0){
            lost_total += lost;
            window_builder_drop(&builder);
        }
        window_split(raw, BLOCK_SAMPLES, front, back);

        imu_sample_t sample = { 0, 0, 0, 0, 0, 0 };
        int read_ok = imu_i2c_read(&sample);
        int action = imu_health_update(&imu_health, read_ok, &sample);
        if(action & IMU_DO_RESET){
            imu_i2c_init();
        }
        if(action & IMU_NOW_LOST){
            imu_lost = 1;
            detect_set_imu_lost(&detect, 1);
            fault_since = to_ms_since_boot(get_absolute_time());
            event(fault_since, EVENT_IMU_LOST, 0);
        }
        if(action & IMU_NOW_BACK){
            imu_lost = 0;
            detect_set_imu_lost(&detect, 0);
            fusion_init(&fusion);
            if(imu_ready){
                int32_t bias[3] = { imu_feat.bias[0], imu_feat.bias[1], imu_feat.bias[2] };
                imu_feat_init(&imu_feat, bias);
            }
            event(to_ms_since_boot(get_absolute_time()), EVENT_IMU_BACK, 0);
        }
        int imu_usable = read_ok && imu_health.state == IMU_STATE_OK;

        if(imu_usable && imu_ready){
            imu_feat_update(&imu_feat, &sample, motor_on);
            turned |= imu_turned(&imu_feat);
        }
        else if(imu_usable){
            int32_t bias[3];
            if(imu_cal_add(&imu_cal, &sample, bias) == 1){
                imu_feat_init(&imu_feat, bias);
                imu_ready = 1;
                event(to_ms_since_boot(get_absolute_time()), EVENT_IMU_CALIBRATED, 0);
            }
        }

        detect_window_t window;
        if(window_builder_add(&builder, front, back, detect_duty_threshold(&detect.front), detect_duty_threshold(&detect.back), to_ms_since_boot(get_absolute_time()), &window)){
            int changed = health_apply(&health, &window);
            if(changed & HEALTH_FRONT_CHANGED){
                event(window.t_ms, EVENT_RF_FRONT, (uint32_t)health.front.reason);
            }
            if(changed & HEALTH_BACK_CHANGED){
                event(window.t_ms, EVENT_RF_BACK, (uint32_t)health.back.reason);
            }
            if(changed && (window.front_fault || window.back_fault)){
                faulty = 1;
                fault_since = window.t_ms;
            }
            faulty = (faulty && (window.front_fault || window.back_fault)) || imu_lost;

            int walking = imu_ready && imu_health.state == IMU_STATE_OK && imu_walking(&imu_feat);
            int alerting = detect_step(&detect, &window) == DETECT_ALERT;
            alert_tier_t next = alert_step(&alert, alerting, detect.slope, detect.level);
            if(imu_ready && imu_health.state == IMU_STATE_OK){
                next = fusion_step(&fusion, next, detect.level, detect.slope, walking, turned);
            }
            turned = 0;
            if(next != tier){
                tier = next;
                event(window.t_ms, EVENT_TIER, (uint32_t)tier);
            }

            char line[RECORD_MAX_LEN];
            if(record_format(&window, line, sizeof(line)) > 0){
                puts(line);
            }
            uint8_t slot[LOG_SLOT_SIZE];
            if(soak_keep_window(&soak, (int)tier, walking)){
                log_make_window(slot, &window);
                flash_log_append(LOG_AREA_WINDOWS, slot);
            }
            if(soak_status_due(&soak, window.t_ms)){
                log_status_t status = { window.t_ms, blocks, lost_total, overflows, worst_us };
                log_make_status(slot, &status);
                keep(LOG_AREA_EVENTS, slot);
            }
        }

        uint32_t now_ms = to_ms_since_boot(get_absolute_time());
        outputs_t out = pattern_alert(tier, now_ms);
        if(faulty && tier <= TIER_1 && pattern_fault_beep(now_ms - fault_since)){
            out.beeper = 1;
        }
        alert_out_set(out.motor, out.beeper);
        motor_on = out.motor;
        handle_usb();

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