#include "imu_feat.h"

#include <string.h>

uint32_t imu_isqrt(uint32_t x){
    uint32_t result = 0;
    uint32_t bit = 1u << 30;
    while(bit > x){
        bit >>= 2;
    }
    while(bit != 0){
        if(x >= result + bit){
            x -= result + bit;
            result = (result >> 1) + bit;
        }
        else{
            result >>= 1;
        }
        bit >>= 2;
    }
    return result;
}

void imu_cal_init(imu_cal_t *cal){
    memset(cal, 0, sizeof(*cal));
}

int imu_cal_add(imu_cal_t *cal, const imu_sample_t *sample, int32_t bias[3]){
    const int16_t value[6] = { sample->gx, sample->gy, sample->gz, sample->ax, sample->ay, sample->az };

    for(int i = 0; i < 6; i++){
        if(cal->n == 0 || value[i] < cal->low[i]){
            cal->low[i] = value[i];
        }
        if(cal->n == 0 || value[i] > cal->high[i]){
            cal->high[i] = value[i];
        }
        if(cal->high[i] - cal->low[i] > (i < 3 ? IMU_STILL_GYRO_LSB : IMU_STILL_ACCEL_LSB)){
            imu_cal_init(cal);
            return -1;
        }
    }
    for(int i = 0; i < 3; i++){
        cal->sum[i] += value[i];
    }
    if(++cal->n < IMU_CAL_SAMPLES){
        return 0;
    }
    for(int i = 0; i < 3; i++){
        bias[i] = cal->sum[i] / (int32_t)IMU_CAL_SAMPLES;
    }
    imu_cal_init(cal);
    return 1;
}

void imu_feat_init(imu_feat_t *feat, const int32_t bias[3]){
    memset(feat, 0, sizeof(*feat));
    for(int i = 0; i < 3; i++){
        feat->bias[i] = bias[i];
    }
    feat->step_armed = 1;
}

static int32_t magnitude(const imu_sample_t *sample){
    uint32_t squared = (uint32_t)(sample->ax * sample->ax) + (uint32_t)(sample->ay * sample->ay) + (uint32_t)(sample->az * sample->az);
    return (int32_t)imu_isqrt(squared);
}

static void update_yaw(imu_feat_t *feat, const imu_sample_t *sample){
    const int16_t accel[3] = { sample->ax, sample->ay, sample->az };
    const int16_t gyro[3] = { sample->gx, sample->gy, sample->gz };
    int64_t dot = 0;
    uint32_t length_squared = 0;

    int32_t total = magnitude(sample);
    int usable = total > IMU_GRAVITY_LOW_LSB && total < IMU_GRAVITY_HIGH_LSB;

    for(int i = 0; i < 3; i++){
        if(feat->samples == 0){
            feat->gravity[i] = accel[i] * 64;
        }
        else if(usable){
            feat->gravity[i] += accel[i] - feat->gravity[i] / 64;
        }
        int32_t g = feat->gravity[i] / 64;
        dot += (int64_t)(gyro[i] - feat->bias[i]) * g;
        length_squared += (uint32_t)(g * g);
    }
    uint32_t length = imu_isqrt(length_squared);
    int32_t rate_lsb = length ? (int32_t)(dot / (int64_t)length) : 0;
    feat->yaw_rate_mdps = (int32_t)((int64_t)rate_lsb * 10000 / IMU_GYRO_LSB_PER_DPS_X10);
    feat->yaw_mdeg += feat->yaw_rate_mdps * IMU_SAMPLE_MS / 1000;
}

static void update_steps(imu_feat_t *feat, const imu_sample_t *sample, int motor_on){
    if(motor_on){
        feat->motor_settle_ms = IMU_MOTOR_SETTLE_MS;
    }
    if(feat->motor_settle_ms > 0){
        feat->motor_settle_ms -= IMU_SAMPLE_MS;
        return;
    }

    int32_t above = magnitude(sample) - IMU_ONE_G_LSB;

    if(feat->since_step_ms <= IMU_STEP_MAX_MS){
        feat->since_step_ms += IMU_SAMPLE_MS;
    }
    else{
        feat->steps_in_a_row = 0;
    }
    if(feat->since_peak_ms <= IMU_STEP_MAX_MS){
        feat->since_peak_ms += IMU_SAMPLE_MS;
    }

    if(above < IMU_STEP_LOW_LSB){
        feat->step_armed = 1;
    }
    else if(above > IMU_STEP_HIGH_LSB && feat->step_armed){
        feat->step_armed = 0;
        int too_soon = feat->steps_in_a_row > 0 && feat->since_peak_ms < IMU_STEP_MIN_MS;
        feat->since_peak_ms = 0;
        if(too_soon){
            if(feat->fast_peaks < IMU_VIBRATION_PEAKS){
                feat->fast_peaks++;
            }
            if(feat->fast_peaks >= IMU_VIBRATION_PEAKS){
                feat->steps_in_a_row = 0;
            }
            return;
        }
        feat->fast_peaks = 0;
        feat->since_step_ms = 0;
        if(feat->steps_in_a_row < IMU_WALK_STEPS){
            feat->steps_in_a_row++;
        }
    }
}

void imu_feat_update(imu_feat_t *feat, const imu_sample_t *sample, int motor_on){
    update_yaw(feat, sample);
    update_steps(feat, sample, motor_on);
    if(feat->samples % 10 == 0){
        feat->yaw_history[(feat->samples / 10) % IMU_TURN_SLOTS] = feat->yaw_mdeg;
    }
    feat->samples++;
}

int imu_walking(const imu_feat_t *feat){
    return feat->steps_in_a_row >= IMU_WALK_STEPS;
}

int imu_turned(const imu_feat_t *feat){
    uint32_t filled = (feat->samples + 9) / 10;
    if(filled > IMU_TURN_SLOTS){
        filled = IMU_TURN_SLOTS;
    }
    for(uint32_t i = 0; i < filled; i++){
        int32_t change = feat->yaw_mdeg - feat->yaw_history[i];
        if(change >= IMU_TURN_MDEG || change <= -IMU_TURN_MDEG){
            return 1;
        }
    }
    return 0;
}