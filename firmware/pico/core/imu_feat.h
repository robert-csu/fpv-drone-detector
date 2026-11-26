#ifndef IMU_FEAT_H
#define IMU_FEAT_H

#include "config.h"

#include <stdint.h>

typedef struct {
    int16_t ax, ay, az; // raw accelerometer
    int16_t gx, gy, gz; // raw gyro
} imu_sample_t;

typedef struct {
    int32_t sum[3];
    int16_t low[6];
    int16_t high[6];
    uint32_t n;
} imu_cal_t;

typedef struct {
    int32_t bias[3];
    int32_t gravity[3]; // slow average of the accelerometer, times 64
    int32_t yaw_rate_mdps; // about the vertical, whatever way the device is held
    int32_t yaw_mdeg; // total angle turned
    int32_t yaw_history[IMU_TURN_SLOTS]; // yaw every 100 ms
    uint32_t samples;
    uint32_t since_step_ms;
    uint32_t since_peak_ms; // any peak, counted or not
    uint32_t fast_peaks; // peaks in a row that came too soon
    uint32_t steps_in_a_row;
    uint32_t motor_settle_ms;
    int step_armed;
} imu_feat_t;

void imu_cal_init(imu_cal_t *cal);

int imu_cal_add(imu_cal_t *cal, const imu_sample_t *sample, int32_t bias[3]);

void imu_feat_init(imu_feat_t *feat, const int32_t bias[3]);

void imu_feat_update(imu_feat_t *feat, const imu_sample_t *sample, int motor_on);

uint32_t imu_isqrt(uint32_t x);

int imu_walking(const imu_feat_t *feat);

int imu_turned(const imu_feat_t *feat);

#endif