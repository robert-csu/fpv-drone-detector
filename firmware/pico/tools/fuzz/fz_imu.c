#include "imu_feat.h"
#include "imu_health.h"
#include <assert.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size){
    imu_cal_t cal; imu_health_t health; imu_feat_t feat; int32_t bias[3] = { 0, 0, 0 };
    imu_cal_init(&cal); imu_health_init(&health);
    if(size >= 6){ for(int i = 0; i < 3; i++) bias[i] = (int16_t)(data[2 * i] | (data[2 * i + 1] << 8)); }
    imu_feat_init(&feat, bias);
    for(size_t at = 6; at + 14 <= size; at += 14){
        imu_sample_t s;
        memcpy(&s, data + at, sizeof(s));
        int repeat = 1 + data[at + 13];
        for(int r = 0; r < repeat; r++){
            imu_health_update(&health, data[at + 12] & 1, &s);
            imu_cal_add(&cal, &s, bias);
            imu_feat_update(&feat, &s, (data[at + 12] >> 1) & 1);
            imu_walking(&feat);
            imu_turned(&feat);
        }
    }
    return 0;
}
