#ifndef MONITOR_H
#define MONITOR_H

#include "detect.h"
#include "health.h"

#include <stddef.h>
#include <stdint.h>

#define MONITOR_MAX_LEN 128

size_t monitor_line(const detect_window_t *window, const health_t *health, int32_t yaw_deg, int walking, char *buf, size_t size);

size_t monitor_backup_line(const detect_window_t *window, const health_t *health, int32_t yaw_deg, int walking, char *buf, size_t size);

#endif
