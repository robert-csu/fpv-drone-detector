#include "monitor.h"
#include "calib.h"
#include "config.h"
#include "ad8317.h"

#include <stdio.h>

#define ADC_FULL_SCALE_MV 3300u

static int side_text(char *buf, size_t size, uint16_t counts, health_reason_t reason){
    uint32_t mv = ((uint32_t)counts * ADC_FULL_SCALE_MV + ADC_MAX_COUNTS / 2) / ADC_MAX_COUNTS;
    int32_t level = adc_to_dbm10(counts);
    uint32_t magnitude = (uint32_t)(level < 0 ? -level : level);
    return snprintf(buf, size, "%lu.%02luV %s%lu.%ludBm %s", (unsigned long)(mv / 1000), (unsigned long)(mv % 1000 / 10),
        level < 0 ? "-" : "", (unsigned long)(magnitude / 10), (unsigned long)(magnitude % 10), health_reason_name(reason));
}

size_t monitor_line(const detect_window_t *window, const health_t *health, int32_t yaw_deg, int walking, char *buf, size_t size){
    char front[40];
    char back[40];
    side_text(front, sizeof(front), window->front_mean, health->front.reason);
    side_text(back, sizeof(back), window->back_mean, health->back.reason);
    int n = snprintf(buf, size, "# front %s | back %s | yaw %ld walking=%d", front, back, (long)yaw_deg, walking);
    return (n < 0 || (size_t)n >= size) ? 0 : (size_t)n;
}

size_t monitor_backup_line(const detect_window_t *window, const health_t *health, int32_t yaw_deg, int walking, char *buf, size_t size){
    uint32_t mv = ad8317_mv_from_counts(window->front_mean);
    int32_t level = adc_to_dbm10(window->front_mean);
    uint32_t magnitude = (uint32_t)(level < 0 ? -level : level);
    int n;
    if(health->front.reason != HEALTH_OK){
        n = snprintf(buf, size, "# front %s | yaw %ld walking=%d", health_reason_name(health->front.reason), (long)yaw_deg, walking);
    }
    else{
        n = snprintf(buf, size, "# front %lu.%02luV %s%lu.%ludBm ok | yaw %ld walking=%d", (unsigned long)(mv / 1000), (unsigned long)(mv % 1000 / 10),
            level < 0 ? "-" : "", (unsigned long)(magnitude / 10), (unsigned long)(magnitude % 10), (long)yaw_deg, walking);
    }
    return (n < 0 || (size_t)n >= size) ? 0 : (size_t)n;
}
