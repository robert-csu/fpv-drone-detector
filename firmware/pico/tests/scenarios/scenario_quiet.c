#include "../harness.h"
#include "../traffic.h"

#include <math.h>
#include <stdio.h>

static double dive_warning(unsigned duty_permille, int wifi_dbm10, int use_quiet){
    detect_t detect;
    traffic_t traffic = { 0, 0, 0 };
    uint16_t wifi = wifi_dbm10 ? dbm10_to_counts(wifi_dbm10) : 0;
    detect_init(&detect);

    for(uint32_t w = 0; ; w++){
        double range = 3000.0 - 4.0 * (double)w;
        if(range <= 5.0){
            return 0.0;
        }
        double level = -52.0 - 20.0 * log10(range / 800.0);
        double counts = (level * 10.0 + 747.0) * 100000.0 / 26079.0;
        uint16_t carrier = add_counts((uint16_t)(counts > 0 ? counts + 0.5 : 0), FLOOR_COUNTS);
        detect_window_t window = traffic_window(&traffic, duty_permille, 0, wifi, carrier, detect_duty_threshold(&detect.front), w * 100u);
        if(!use_quiet){
            window.front_quiet = 0;
        }
        if(detect_step(&detect, &window) == DETECT_ALERT){
            return range / 40.0;
        }
    }
}

int main(void){
    static const struct { const char *name; unsigned duty; int level; } cases[] = {
        { "30% duty Wi-Fi at -45 dBm", 300, -450 },
        { "50% duty Wi-Fi at -45 dBm", 500, -450 },
        { "50% duty Wi-Fi at -35 dBm", 500, -350 },
    };
    double alone = dive_warning(500, 0, 1);
    printf("%-28s warning %5.1f s\n", "no Wi-Fi", alone);

    for(size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); k++){
        double with = dive_warning(cases[k].duty, cases[k].level, 1);
        double without = dive_warning(cases[k].duty, cases[k].level, 0);
        printf("%-28s warning %5.1f s (mean level only: %5.1f s)\n", cases[k].name, with, without);
        CHECK(with >= alone - 1.5);
        CHECK(with > without);
    }
    return harness_exit();
}