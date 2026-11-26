#ifndef IMU_HEALTH_H
#define IMU_HEALTH_H

#include "config.h"
#include "imu_feat.h"

#include <stdint.h>

typedef enum {
    IMU_STATE_OK = 0,
    IMU_STATE_RETRYING, // not usable, being reset
    IMU_STATE_LOST      // given up for now, still being retried
} imu_state_t;

#define IMU_DO_RESET 1
#define IMU_NOW_LOST 2
#define IMU_NOW_BACK 4

typedef struct {
    imu_state_t state;
    imu_sample_t last;
    uint32_t same; // identical readings in a row
    uint32_t run;  // bad reads in a row while OK, good reads in a row while not
    uint32_t down; // samples since it stopped being OK
} imu_health_t;

void imu_health_init(imu_health_t *health);

int imu_health_update(imu_health_t *health, int read_ok, const imu_sample_t *sample);

#endif