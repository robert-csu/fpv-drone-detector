#include "pico/stdlib.h"

#include "../core/alert.h"
#include "../core/detect.h"
#include "../core/fusion.h"
#include "../core/health.h"
#include "../core/imu_feat.h"
#include "../core/imu_health.h"
#include "../core/pattern.h"
#include "../core/record.h"
#include "../core/window.h"
#include "../drivers/alert_out.h"
#include "../drivers/imu_i2c.h"
#include "../drivers/rf_adc.h"

#include <stdio.h>

#define STATUS_EVERY_BLOCKS 1000u

static detect_t detect;
static health_t health;
static alert_t alert;
static fusion_t fusion;
static imu_cal_t imu_cal;
static imu_feat_t imu_feat;
static imu_health_t imu_health;
static window_builder_t builder;
static uint16_t front[BLOCK_SAMPLES];
static uint16_t back[BLOCK_SAMPLES];


static void report(const char *side, const sector_health_t *sector, uint32_t t_ms){
    if(sector->reason == HEALTH_OK){
        printf("# INFO t=%lu rf %s recovered\n", (unsigned long)t_ms, side);
    }
    else{
        printf("# WARN t=%lu rf %s DEGRADED reason=%s\n", (unsigned long)t_ms, side, health_reason_name(sector->reason));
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
    int imu_ready = 0;
    int motor_on = 0;
    int turned = 0;
    rf_adc_start();

    uint32_t blocks = 0, lost_total = 0, overflows = 0, worst_us = 0;
    alert_tier_t tier = TIER_NONE;
    int faulty = 0;
    int imu_lost = 0;
    uint32_t fault_since = 0;
    while(1){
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
            printf("# WARN t=%lu imu DEGRADED, fusion off\n", (unsigned long)fault_since);
        }
        if(action & IMU_NOW_BACK){
            imu_lost = 0;
            detect_set_imu_lost(&detect, 0);
            fusion_init(&fusion);
            if(imu_ready){
                int32_t bias[3] = { imu_feat.bias[0], imu_feat.bias[1], imu_feat.bias[2] };
                imu_feat_init(&imu_feat, bias);
            }
            printf("# INFO imu recovered\n");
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
                printf("# INFO imu calibrated\n");
            }
        }

        detect_window_t window;
        if(window_builder_add(&builder, front, back, detect_duty_threshold(&detect.front), detect_duty_threshold(&detect.back), to_ms_since_boot(get_absolute_time()), &window)){
            int changed = health_apply(&health, &window);
            if(changed & HEALTH_FRONT_CHANGED){
                report("front", &health.front, window.t_ms);
            }
            if(changed & HEALTH_BACK_CHANGED){
                report("back", &health.back, window.t_ms);
            }
            if(changed && (window.front_fault || window.back_fault)){
                faulty = 1;
                fault_since = window.t_ms;
            }
            faulty = (faulty && (window.front_fault || window.back_fault)) || imu_lost;

            int alerting = detect_step(&detect, &window) == DETECT_ALERT;
            alert_tier_t next = alert_step(&alert, alerting, detect.slope, detect.level);
            if(imu_ready && imu_health.state == IMU_STATE_OK){
                next = fusion_step(&fusion, next, detect.level, detect.slope, imu_walking(&imu_feat), turned);
            }
            turned = 0;
            if(next != tier){
                tier = next;
                printf("# INFO t=%lu tier=%d\n", (unsigned long)window.t_ms, (int)tier);
            }
            char line[RECORD_MAX_LEN];
            if(record_format(&window, line, sizeof(line)) > 0){
                puts(line);
            }
        }

        uint32_t now_ms = to_ms_since_boot(get_absolute_time());
        outputs_t out = pattern_alert(tier, now_ms);
        if(faulty && tier <= TIER_1 && pattern_fault_beep(now_ms - fault_since)){
            out.beeper = 1;
        }
        alert_out_set(out.motor, out.beeper);
        motor_on = out.motor;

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