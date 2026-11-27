#include "alert.h"
#include "detect.h"
#include "fusion.h"
#include "health.h"
#include "pattern.h"
#include "record.h"
#include "soak.h"
#include <assert.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size){
    static detect_t d; static health_t h; static alert_t a; static fusion_t f; static soak_t s;
    detect_init(&d); health_init(&h); alert_init(&a); fusion_init(&f); soak_init(&s);
    size_t at = 0;
    uint32_t t = 0;
    uint16_t prev[6] = { 856, 856, 0, 0, 856, 856 };
    while(at + 8 <= size){
        const uint8_t *p = data + at; at += 8;
        uint16_t v[6];
        for(int i = 0; i < 6; i++){
            v[i] = (p[0] & 0x80) ? (uint16_t)((p[1 + i % 4] << 8) | p[1 + (i + 1) % 4]) : (uint16_t)(prev[i] + (int8_t)p[1 + i % 4] / 4);
            prev[i] = v[i];
        }
        detect_window_t w = { .t_ms = t, .n_blocks = (p[5] & 0x07) == 0 ? 0 : WINDOW_BLOCKS, .front_mean = v[0], .back_mean = v[1],
            .front_gap_permille = v[2], .back_gap_permille = v[3], .front_quiet = v[4], .back_quiet = v[5],
            .front_flat = (p[5] >> 3) & 1, .back_flat = (p[5] >> 4) & 1 };
        t += 100u + ((p[6] == 255) ? 0x7FFFFFFFu : 0u);
        int repeat = 1 + (p[7] & 0x3F);
        for(int r = 0; r < repeat; r++){
            health_apply(&h, &w);
            if(p[6] & 1) detect_set_imu_lost(&d, (p[6] >> 1) & 1);
            detect_state_t state = detect_step(&d, &w);
            assert(state <= DETECT_DEGRADED);
            assert(d.qualifying <= d.confirm);
            assert(!(w.front_fault && w.back_fault) || state == DETECT_DEGRADED);
            alert_tier_t tier = alert_step(&a, state == DETECT_ALERT, d.slope, d.level);
            assert(tier <= TIER_3);
            alert_tier_t out = fusion_step(&f, tier, d.level, d.slope, (p[5] >> 5) & 1, (p[5] >> 6) & 1);
            assert((out == TIER_NONE) == (tier == TIER_NONE));
            assert(out == tier || out == TIER_1);
            pattern_alert(out, w.t_ms);
            soak_keep_window(&s, (int)out, p[5] & 1);
            soak_status_due(&s, w.t_ms);
            char line[RECORD_MAX_LEN];
            size_t n = record_format(&w, line, sizeof(line));
            assert(n > 0 && n == strlen(line));
        }
    }
    return 0;
}
