#include "../harness.h"
#include "../traffic.h"

#include <math.h>
#include <stdio.h>

static double dive_warning(unsigned duty_permille){
    detect_t detect;
    traffic_t traffic = { 0, 0, 0 };
    detect_init(&detect);

    for(uint32_t w = 0; ; w++){
        double range = 3000.0 - 4.0 * (double)w;
        if(range <= 5.0){
            return 0.0;
        }
        double level = -52.0 - 20.0 * log10(range / 800.0);
        double counts = (level * 10.0 + 747.0) * 100000.0 / 26079.0;
        detect_window_t window = traffic_window(&traffic, duty_permille, 0, (uint16_t)(counts > 0 ? counts + 0.5 : 0), FLOOR_COUNTS, detect_duty_threshold(&detect.front), w * 100u);
        if(detect_step(&detect, &window) == DETECT_ALERT){
            return range / 40.0;
        }
    }
}


static double router_alert_s(unsigned duty_permille, int walking){
    detect_t detect;
    traffic_t traffic = { 0, 0, 0 };
    uint32_t alert_windows = 0;
    detect_init(&detect);

    for(uint32_t w = 0; w < 3000; w++){
        double distance = 100.0 - 0.14 * (double)w;
        if(distance < 5.0){
            distance = 5.0;
        }
        double level = walking ? -30.0 - 20.0 * log10(distance / 5.0) : -35.0;
        detect_window_t window = traffic_window(&traffic, duty_permille, 0, dbm10_to_counts((int)(level * 10.0)), FLOOR_COUNTS, detect_duty_threshold(&detect.front), w * 100u);
        if(detect_step(&detect, &window) == DETECT_ALERT){
            alert_windows++;
        }
    }
    return alert_windows / 10.0;
}

int main(void){
    static const unsigned duties[] = { 600, 700, 800, 900 };
    for(size_t k = 0; k < sizeof(duties) / sizeof(duties[0]); k++){
        printf("D5  dive at %2u%% duty            warning %5.1f s\n", duties[k] / 10, dive_warning(duties[k]));
    }
    CHECK(dive_warning(800) >= 11.0);
    CHECK(dive_warning(900) >= 13.0);

    double busy = router_alert_s(800, 0);
    printf("router 80%% busy from power-on    %5.1f s in ALERT\n", busy);
    CHECK(busy == 0.0);

    printf("walking to an 80%% busy router    %5.1f s in ALERT (known cost)\n", router_alert_s(800, 1));
    double walking = router_alert_s(600, 1);
    printf("walking to a 60%% busy router     %5.1f s in ALERT\n", walking);
    CHECK(walking == 0.0);
    return harness_exit();
}
