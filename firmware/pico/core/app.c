#include "app.h"
#include "monitor.h"
#include "record.h"

#include <string.h>

static void keep(app_t *app, const uint8_t slot[LOG_SLOT_SIZE]){
    char line[128];
    if(log_text(slot, line, sizeof(line)) > 0){
        app->hooks.print(app->hooks.context, line);
    }
    app->hooks.store(app->hooks.context, LOG_AREA_EVENTS, slot);
}

static void event(app_t *app, uint32_t t_ms, event_code_t code, uint32_t value){
    uint8_t slot[LOG_SLOT_SIZE];
    log_make_event(slot, t_ms, code, value);
    keep(app, slot);
}

void app_init(app_t *app, app_hooks_t hooks, boot_reason_t reason, uint32_t boot_number){
    memset(app, 0, sizeof(*app));
    app->hooks = hooks;
    detect_init(&app->detect);
    health_init(&app->health);
    alert_init(&app->alert);
    fusion_init(&app->fusion);
    imu_cal_init(&app->imu_cal);
    imu_health_init(&app->imu_health);
    soak_init(&app->soak);

    uint8_t slot[LOG_SLOT_SIZE];
    log_make_boot(slot, reason, boot_number);
    keep(app, slot);
}

int app_imu(app_t *app, int read_ok, const imu_sample_t *sample, uint32_t now_ms){
    int action = imu_health_update(&app->imu_health, read_ok, sample);
    if(action & IMU_NOW_LOST){
        app->imu_lost = 1;
        detect_set_imu_lost(&app->detect, 1);
        app->fault_since = now_ms;
        event(app, now_ms, EVENT_IMU_LOST, 0);
    }
    if(action & IMU_NOW_BACK){
        app->imu_lost = 0;
        detect_set_imu_lost(&app->detect, 0);
        fusion_init(&app->fusion);
        if(app->imu_ready){
            int32_t bias[3] = { app->imu_feat.bias[0], app->imu_feat.bias[1], app->imu_feat.bias[2] };
            imu_feat_init(&app->imu_feat, bias);
        }
        event(app, now_ms, EVENT_IMU_BACK, 0);
    }

    if(read_ok && app->imu_health.state == IMU_STATE_OK){
        if(app->imu_ready){
            imu_feat_update(&app->imu_feat, sample, app->motor_on);
            app->turned |= imu_turned(&app->imu_feat);
        }
        else{
            int32_t bias[3];
            if(imu_cal_add(&app->imu_cal, sample, bias) == 1){
                imu_feat_init(&app->imu_feat, bias);
                app->imu_ready = 1;
                event(app, now_ms, EVENT_IMU_CALIBRATED, 0);
            }
        }
    }
    return (action & IMU_DO_RESET) != 0;
}

void app_window(app_t *app, detect_window_t *window, const log_status_t *counters){
    int changed = health_apply(&app->health, window);
    if(app->backup){
        changed &= ~HEALTH_BACK_CHANGED;
        window->back_fault = 1;
    }
    if(changed & HEALTH_FRONT_CHANGED){
        event(app, window->t_ms, EVENT_RF_FRONT, (uint32_t)app->health.front.reason);
    }
    if(changed & HEALTH_BACK_CHANGED){
        event(app, window->t_ms, EVENT_RF_BACK, (uint32_t)app->health.back.reason);
    }
    int rf_fault = window->front_fault || (!app->backup && window->back_fault);
    if(changed && rf_fault){
        app->faulty = 1;
        app->fault_since = window->t_ms;
    }
    app->faulty = (app->faulty && rf_fault) || app->imu_lost;

    int imu_ok = app->imu_ready && app->imu_health.state == IMU_STATE_OK;
    int walking = imu_ok && imu_walking(&app->imu_feat);
    int alerting = detect_step(&app->detect, window) == DETECT_ALERT;
    alert_tier_t next = alert_step(&app->alert, alerting, app->detect.slope, app->detect.level);
    if(imu_ok){
        next = fusion_step(&app->fusion, next, app->detect.level, app->detect.slope, walking, app->turned);
    }
    app->turned = 0;
    if(next != app->tier){
        app->tier = next;
        event(app, window->t_ms, EVENT_TIER, (uint32_t)next);
    }

    if(app->monitoring){
        if(app->monitor_count++ % MONITOR_EVERY_WINDOWS == 0){
            char line[MONITOR_MAX_LEN];
            int32_t yaw = imu_ok ? app->imu_feat.yaw_mdeg / 1000 : 0;
            size_t length = app->backup ? monitor_backup_line(window, &app->health, yaw, walking, line, sizeof(line))
                                        : monitor_line(window, &app->health, yaw, walking, line, sizeof(line));
            if(length > 0){
                app->hooks.print(app->hooks.context, line);
            }
        }
    }
    else{
        char line[RECORD_MAX_LEN];
        if(record_format(window, line, sizeof(line)) > 0){
            app->hooks.print(app->hooks.context, line);
        }
    }

    uint8_t slot[LOG_SLOT_SIZE];
    if(soak_keep_window(&app->soak, (int)app->tier, walking)){
        log_make_window(slot, window);
        app->hooks.store(app->hooks.context, LOG_AREA_WINDOWS, slot);
    }
    if(soak_status_due(&app->soak, window->t_ms)){
        log_status_t status = *counters;
        status.t_ms = window->t_ms;
        log_make_status(slot, &status);
        keep(app, slot);
    }
}

outputs_t app_outputs(app_t *app, uint32_t now_ms){
    if(app->test_tier != TIER_NONE && (int32_t)(now_ms - app->test_until) >= 0){
        app->test_tier = TIER_NONE;
    }
    alert_tier_t tier = app->test_tier != TIER_NONE ? app->test_tier : app->tier;
    outputs_t out = pattern_alert(tier, now_ms);
    if(app->faulty && tier <= TIER_1 && pattern_fault_beep(now_ms - app->fault_since)){
        out.beeper = 1;
    }
    app->motor_on = out.motor;
    return out;
}

command_t app_command(app_t *app, int c, uint32_t now_ms){
    command_t command = soak_command(&app->soak, c);
    if(command == COMMAND_MONITOR){
        app->monitoring = !app->monitoring;
        app->monitor_count = 0;
        return COMMAND_NONE;
    }
    if(command == COMMAND_TEST){
        app->test_tier = app->test_tier == TIER_3 ? TIER_NONE : (alert_tier_t)(app->test_tier + 1);
        app->test_until = now_ms + APP_TEST_TIER_MS;
        return COMMAND_NONE;
    }
    return command;
}
