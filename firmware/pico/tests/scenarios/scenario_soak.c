#include "../harness.h"
#include "../rng.h"
#include "../../core/calib.h"
#include "../../core/detect.h"
#include "../../core/config.h"

#include <stdio.h>

#define HOUR 36000u // windows
#define HOURS 48u
#define DIVE_START 18000u // half way through each hour
#define DIVE_WINDOWS 300u // 30 s from the floor to -35 dBm: below the absolute level, so the trend rule must catch it
#define FLOOR_DBM10 (-524)

int main(void){
    detect_t detect;
    uint32_t dives_alerted = 0;
    uint32_t alerts_outside_dives = 0;
    uint32_t bad_states = 0;
    uint32_t bad_baselines = 0;
    uint32_t t_ms = 0xFFFF0000u; // wraps about a minute in
    detect_init(&detect);

    for(uint32_t hour = 0; hour < HOURS; hour++){
        int alerted = 0;
        for(uint32_t i = 0; i < HOUR; i++){
            uint32_t cycle = (hour * HOUR + i) % (8u * HOUR);
            int offset = cycle < 4u * HOUR ? -50 + (int)(cycle / 1440u) : 50 - (int)((cycle - 4u * HOUR) / 1440u);
            int level = FLOOR_DBM10;
            uint16_t gap = 0;
            int in_dive = i >= DIVE_START && i < DIVE_START + DIVE_WINDOWS;

            if(in_dive){
                level = FLOOR_DBM10 + (int)((i - DIVE_START) * 174u / DIVE_WINDOWS);
            }
            else if((i / 600u) % 7u == 3u){
                level = -450 + (int)(rng() % 21);
                gap = (uint16_t)(200 + rng() % 600);
            }

            uint16_t counts = (uint16_t)((int)dbm10_to_adc(level + offset) + (int)(rng() % 5) - 2);
            detect_window_t window = { .t_ms = t_ms, .n_blocks = (rng() % 5000 == 0 && !in_dive) ? 0 : WINDOW_BLOCKS, .front_mean = counts, .back_mean = counts, .front_gap_permille = gap, .back_gap_permille = gap };
            detect_state_t state = detect_step(&detect, &window);
            t_ms += 100u;

            if(state == DETECT_ALERT){
                if(in_dive){
                    alerted = 1;
                }
                else{
                    alerts_outside_dives++;
                }
            }
            if(state != DETECT_IDLE && state != DETECT_WATCH && state != DETECT_ALERT){
                bad_states++;
            }
            if(baseline_ready(&detect.front.baseline) && i % 600u == 0u){
                int32_t error = baseline_dbm10(&detect.front.baseline) - (FLOOR_DBM10 + offset);
                if(error < -60 || error > 60){
                    bad_baselines++;
                }
            }
        }
        dives_alerted += (uint32_t)alerted;
    }
    printf("soak: %u h, %u/%u dives alerted, ALERT windows outside dives %u\n", (unsigned)HOURS, (unsigned)dives_alerted, (unsigned)HOURS, (unsigned)alerts_outside_dives);
    CHECK_EQ_INT(dives_alerted, HOURS);
    CHECK_EQ_INT(alerts_outside_dives, 0);
    CHECK_EQ_INT(bad_states, 0);
    CHECK_EQ_INT(bad_baselines, 0);
    return harness_exit();
}