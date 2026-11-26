#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>

#include "../core/detect.h"
#include "../core/config.h"
#include "../core/health.h"

#define MAX_FIELDS 10

static size_t read_fields(const char *line, uint32_t values[MAX_FIELDS]){
    size_t count = 0;
    const char *p = line;
    while(count < MAX_FIELDS){
        if(*p < '0' || *p > '9'){
            return 0;
        }
        char *end = NULL;
        errno = 0;
        unsigned long long value = strtoull(p, &end, 10);
        if(errno != 0 || value > UINT32_MAX){
            return 0;
        }
        values[count++] = (uint32_t)value;
        if(*end == '\0'){
            return count;
        }
        if(*end != ','){
            return 0;
        }
        p = end + 1;
    }
    return 0;
}

int main(void){
    char line[256];
    detect_t detect;
    health_t health;

    detect_init(&detect);
    health_init(&health);
    while (fgets(line, sizeof(line), stdin) != NULL) {
        size_t n = strlen(line);
        if (n == sizeof(line) - 1 && line[n - 1] != '\n') {
            fprintf(stderr, "replay: line too long\n");
            return 1;
        }
        while(n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) {
            line[--n] = '\0';
        }
        if(n == 0 || line[0] == '#'){
            continue;
        }

        uint32_t v[MAX_FIELDS] = { 0 };
        size_t fields = read_fields(line, v);
        if(fields != 3 && fields != 5 && fields != 8 && fields != 10){
            fprintf(stderr, "replay: malformed line: %s\n", line);
            return 1;
        }
        uint32_t t_ms = v[0], front = v[1], back = v[2];
        uint32_t front_gap = v[3], back_gap = v[4];
        uint32_t front_quiet = v[5], back_quiet = v[6];
        uint32_t n_blocks = fields >= 8 ? v[7] : WINDOW_BLOCKS;
        uint32_t front_flat = v[8], back_flat = v[9];


        if (front > UINT16_MAX || back > UINT16_MAX) {
            fprintf(stderr, "replay: value out of range (max 65535): %s\n", line);
            return 1;
        }
        if (front_gap > 1000 || back_gap > 1000) {
            fprintf(stderr, "replay: gap out of range (max 1000): %s\n", line);
            return 1;
        }
        if (front_quiet > UINT16_MAX || back_quiet > UINT16_MAX || n_blocks > WINDOW_BLOCKS) {
            fprintf(stderr, "replay: quiet level or block count out of range: %s\n", line);
            return 1;
        }

        if (front_flat > 1 || back_flat > 1) {
            fprintf(stderr, "replay: flat flag must be 0 or 1: %s\n", line);
            return 1;
        }

        detect_window_t window = { .t_ms = t_ms, .n_blocks = n_blocks, .front_mean = (uint16_t)front, .back_mean = (uint16_t)back, .front_gap_permille = (uint16_t)front_gap, .back_gap_permille = (uint16_t)back_gap, .front_quiet = (uint16_t)front_quiet, .back_quiet = (uint16_t)back_quiet, .front_flat = (uint16_t)front_flat, .back_flat = (uint16_t)back_flat };
        health_apply(&health, &window);
        detect_state_t state = detect_step(&detect, &window);
        printf("%lu,%s\n", (unsigned long)t_ms, detect_state_name(state));
    }
    return 0;
}