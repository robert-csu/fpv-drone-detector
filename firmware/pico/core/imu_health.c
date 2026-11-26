#include "imu_health.h"

#include <string.h>

void imu_health_init(imu_health_t *health){
    memset(health, 0, sizeof(*health));
}

static int same_reading(const imu_sample_t *a, const imu_sample_t *b){
    return a->ax == b->ax && a->ay == b->ay && a->az == b->az && a->gx == b->gx && a->gy == b->gy && a->gz == b->gz;
}

static int reading_is_good(imu_health_t *health, int read_ok, const imu_sample_t *sample){
    if(!read_ok){
        return 0;
    }
    if(same_reading(sample, &health->last)){
        if(health->same < IMU_FROZEN_SAMPLES){
            health->same++;
        }
    }
    else{
        health->same = 0;
        health->last = *sample;
    }
    return health->same < IMU_FROZEN_SAMPLES;
}

int imu_health_update(imu_health_t *health, int read_ok, const imu_sample_t *sample){
    int good = reading_is_good(health, read_ok, sample);

    if(health->state == IMU_STATE_OK){
        if(good){
            health->run = 0;
            return 0;
        }
        if(++health->run < IMU_FAIL_ERRORS){
            return 0;
        }
        health->state = IMU_STATE_RETRYING;
        health->run = 0;
        health->down = 0;
        return IMU_DO_RESET;
    }

    health->run = good ? health->run + 1 : 0;
    if(health->run >= IMU_GOOD_SAMPLES){
        int was_lost = health->state == IMU_STATE_LOST;
        health->state = IMU_STATE_OK;
        health->run = 0;
        return was_lost ? IMU_NOW_BACK : 0;
    }

    int action = 0;
    health->down++;
    if(!good && health->down % IMU_RESET_EVERY_SAMPLES == 0){
        action |= IMU_DO_RESET;
    }
    if(health->state == IMU_STATE_RETRYING && health->down >= IMU_GIVE_UP_SAMPLES){
        health->state = IMU_STATE_LOST;
        action |= IMU_NOW_LOST;
    }
    return action;
}
