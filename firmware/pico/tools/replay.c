#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "../core/detect.h"
#include "../core/config.h"

int main(void){
    char line[256];
    detect_t detect;

    detect_init(&detect);
    while (fgets(line, sizeof(line), stdin) != NULL) {
        size_t n = strlen(line);
        if (n == sizeof(line) - 1 && line[n - 1] != '\n') {
            fprintf(stderr, "replay: line too long\n");
            return 1;
        }
        while(n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) {
            line[--n] = '\0';
        }
        if(n == 0){
            continue;
        }

        unsigned t_ms, front, back;
        unsigned front_gap = 0, back_gap = 0;
        int consumed = 0;
        if (strspn(line, "0123456789,") != n) {
            fprintf(stderr, "replay: malformed line: %s\n", line);
            return 1;
        }
        int fields = sscanf(line, "%u,%u,%u,%u,%u%n", &t_ms, &front, &back, &front_gap, &back_gap, &consumed);
        if(fields != 5 || line[consumed] != '\0'){
            front_gap = 0;
            back_gap = 0;
            consumed = 0;
            fields = sscanf(line, "%u,%u,%u%n", &t_ms, &front, &back, &consumed);
            if(fields != 3 || line[consumed] != '\0'){
                fprintf(stderr, "replay: malformed line: %s\n", line);
                return 1;
            }
        }
        if (front > UINT16_MAX || back > UINT16_MAX) {
            fprintf(stderr, "replay: value out of range (max 65535): %s\n", line);
            return 1;
        }
        if (front_gap > 1000 || back_gap > 1000) {
            fprintf(stderr, "replay: gap out of range (max 1000): %s\n", line);
            return 1;
        }

        detect_window_t window = { .t_ms = t_ms, .n_blocks = WINDOW_BLOCKS, .front_mean = (uint16_t)front, .back_mean = (uint16_t)back, .front_gap_permille = (uint16_t)front_gap, .back_gap_permille = (uint16_t)back_gap };
        detect_state_t state = detect_step(&detect, &window);
        printf("%u,%s\n", t_ms, detect_state_name(state));
    }
    return 0;
}