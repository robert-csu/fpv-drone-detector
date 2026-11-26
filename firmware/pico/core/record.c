#include "record.h"

#include <stdio.h>

size_t record_format(const detect_window_t *window, char *buf, size_t size){
    int n = snprintf(buf, size, "%lu,%u,%u,%u,%u,%u,%u,%lu,%u,%u",
        (unsigned long)window->t_ms, window->front_mean, window->back_mean, window->front_gap_permille,
        window->back_gap_permille, window->front_quiet, window->back_quiet, (unsigned long)window->n_blocks,
        window->front_flat, window->back_flat);
    if(n < 0 || (size_t)n >= size){
        return 0;
    }
    return (size_t)n;
}
