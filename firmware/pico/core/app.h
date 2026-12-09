#ifndef APP_H
#define APP_H

#include "alert.h"
#include "detect.h"
#include "fusion.h"
#include "health.h"
#include "imu_feat.h"
#include "imu_health.h"
#include "logfmt.h"
#include "pattern.h"
#include "soak.h"

#include <stdint.h>


typedef struct {
    void (*print)(void *context, const char *line);
    void (*store)(void *context, log_area_id_t area, const uint8_t slot[LOG_SLOT_SIZE]);
    void *context;
} app_hooks_t;

typedef struct {
    app_hooks_t hooks;
    detect_t detect;
    health_t health;
    alert_t alert;
    fusion_t fusion;
    imu_cal_t imu_cal;
    imu_feat_t imu_feat;
    imu_health_t imu_health;
    soak_t soak;
    alert_tier_t tier;
    int imu_ready;
    int motor_on;
    int turned;
    int faulty;
    int imu_lost;
    uint32_t fault_since;
    int monitoring;
    uint32_t monitor_count;
    alert_tier_t test_tier;
    uint32_t test_until;
    int silent;
} app_t;

void app_init(app_t *app, app_hooks_t hooks, boot_reason_t reason, uint32_t boot_number);

int app_imu(app_t *app, int read_ok, const imu_sample_t *sample, uint32_t now_ms);

void app_window(app_t *app, detect_window_t *window, const log_status_t *counters);

outputs_t app_outputs(app_t *app, uint32_t now_ms);

command_t app_command(app_t *app, int c, uint32_t now_ms);

#endif
