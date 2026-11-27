#include "../harness.h"
#include "../../core/monitor.h"

#include <string.h>

static void test_the_line(void){
    health_t health;
    health_init(&health);
    health.back.reason = HEALTH_LOW;
    detect_window_t window = { .front_mean = 856, .back_mean = 0 };
    char buf[MONITOR_MAX_LEN];
    const char *expected = "# front 0.69V -52.4dBm ok | back 0.00V -74.7dBm low | yaw -90 walking=1";
    CHECK_EQ_INT(monitor_line(&window, &health, -90, 1, buf, sizeof(buf)), strlen(expected));
    CHECK(strcmp(buf, expected) == 0);
}

static void test_positive_levels_and_small_buffers(void){
    health_t health;
    health_init(&health);
    detect_window_t window = { .front_mean = 4095, .back_mean = 4095 };
    char buf[MONITOR_MAX_LEN];
    CHECK(monitor_line(&window, &health, 2147483, 0, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "3.30V 32.1dBm") != NULL);
    CHECK_EQ_INT(monitor_line(&window, &health, 0, 0, buf, 10), 0);
}

int main(void){
    test_the_line();
    test_positive_levels_and_small_buffers();
    return harness_exit();
}
