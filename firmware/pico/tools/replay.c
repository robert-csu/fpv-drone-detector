#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "../core/detect.h"
#include "../core/config.h"
#include "../core/health.h"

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

        unsigned t_ms, front, back;
        unsigned front_gap = 0, back_gap = 0;
        unsigned front_quiet = 0, back_quiet = 0;
        unsigned n_blocks = WINDOW_BLOCKS;
        unsigned front_flat = 0, back_flat = 0;
        int consumed = 0;
        if (strspn(line, "0123456789,") != n) {
            fprintf(stderr, "replay: malformed line: %s\n", line);
            return 1;
        }

        size_t commas = 0;
        for(size_t i = 0; i < n; i++){
            commas += line[i] == ',';
        }
        int fields = 0;
        if(commas == 9){
            fields = sscanf(line, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u%n", &t_ms, &front, &back, &front_gap, &back_gap, &front_quiet, &back_quiet, &n_blocks, &front_flat, &back_flat, &consumed);
        }
        else if(commas == 7){
            fields = sscanf(line, "%u,%u,%u,%u,%u,%u,%u,%u%n", &t_ms, &front, &back, &front_gap, &back_gap, &front_quiet, &back_quiet, &n_blocks, &consumed);
        }
        else if(commas == 4){
            fields = sscanf(line, "%u,%u,%u,%u,%u%n", &t_ms, &front, &back, &front_gap, &back_gap, &consumed);
        }
        else if(commas == 2){
            fields = sscanf(line, "%u,%u,%u%n", &t_ms, &front, &back, &consumed);
        }
        if(fields != (int)commas + 1 || line[consumed] != '\0'){
            fprintf(stderr, "replay: malformed line: %s\n", line);
            return 1;
        }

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
        printf("%u,%s\n", t_ms, detect_state_name(state));
    }
    return 0;
}