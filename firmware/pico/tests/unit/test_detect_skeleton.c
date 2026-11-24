#include "../harness.h"
#include "../../core/detect.h"
#include <string.h>

static void test_init_is_idle(void){
    detect_t detect;
    memset(&detect, 0xA5, sizeof(detect));
    detect_init(&detect);
    CHECK_EQ_INT(detect.state, DETECT_IDLE);
}

static void test_empty_window_is_idle_and_safe(void){
    detect_t detect;
    detect_window_t window = { .t_ms = 0, .n_blocks = 0 };
    detect_init(&detect);
    CHECK_EQ_INT(detect.state, DETECT_IDLE);
    CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
}

static void test_many_empty_windows_stay_idle(void){
    detect_t detect;
    detect_window_t window = { .t_ms = 0, .n_blocks = 0 };
    detect_init(&detect);
    for(uint32_t i = 0; i < 100000; i++){
        window.t_ms = i * 100u;
        CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
    }
}

static void test_timestamp_wrap_is_safe(void){
    detect_t detect;
    detect_window_t window = { .t_ms = 0xFFFFFFF0u };
    detect_init(&detect);
    CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
    window.t_ms = 0x50u;
    CHECK_EQ_INT(detect_step(&detect, &window), DETECT_IDLE);
}

static void test_state_names(void){
    CHECK(strcmp(detect_state_name(DETECT_IDLE), "IDLE") == 0);
    CHECK(strcmp(detect_state_name(DETECT_WATCH), "WATCH") == 0);
    CHECK(strcmp(detect_state_name(DETECT_ALERT), "ALERT") == 0);
    CHECK(strcmp(detect_state_name(DETECT_DEGRADED), "DEGRADED") == 0);
    CHECK(detect_state_name((detect_state_t)99) != NULL);
}

int main(void){
    test_init_is_idle();
    test_empty_window_is_idle_and_safe();
    test_many_empty_windows_stay_idle();
    test_timestamp_wrap_is_safe();
    test_state_names();
    return harness_exit();
}
