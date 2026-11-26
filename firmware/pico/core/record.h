#ifndef RECORD_H
#define RECORD_H

#include "detect.h"

#include <stddef.h>

#define RECORD_MAX_LEN 80

size_t record_format(const detect_window_t *window, char *buf, size_t size);

#endif