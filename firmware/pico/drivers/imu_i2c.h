#ifndef IMU_I2C_H
#define IMU_I2C_H

#include "../core/imu_feat.h"

int imu_i2c_init(void);

int imu_i2c_read(imu_sample_t *sample);

#endif