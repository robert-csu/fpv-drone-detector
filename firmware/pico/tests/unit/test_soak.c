#include "../harness.h"
#include "../rng.h"
#include "../../core/soak.h"

static soak_t soak;

static uint32_t kept(uint32_t n, int tier, int walking){
    uint32_t count = 0;
    for(uint32_t i = 0; i < n; i++){
        count += (uint32_t)soak_keep_window(&soak, tier, walking);
    }
    return count;
}

static void test_quiet_and_still_keeps_nothing(void){
    soak_init(&soak);
    CHECK_EQ_INT(kept(1000, 0, 0), 0);
    CHECK_EQ_INT(kept(1000, 1, 0), 0);
}

static void test_walking_keeps_everything(void){
    soak_init(&soak);
    CHECK_EQ_INT(kept(1000, 0, 1), 1000);
}

static void test_each_alert_keeps_ten_seconds(void){
    soak_init(&soak);
    CHECK_EQ_INT(kept(1000, 2, 0), SOAK_ALERT_WINDOWS);
    kept(5, 0, 0);
    CHECK_EQ_INT(kept(1000, 3, 0), SOAK_ALERT_WINDOWS);
}

static void test_status_is_hourly_and_survives_the_wrap(void){
    soak_init(&soak);
    CHECK(soak_status_due(&soak, 0));
    CHECK(!soak_status_due(&soak, SOAK_STATUS_EVERY_MS - 1));
    CHECK(soak_status_due(&soak, SOAK_STATUS_EVERY_MS));

    soak.status_at_ms = UINT32_MAX - 10;
    CHECK(!soak_status_due(&soak, UINT32_MAX - 11));
    CHECK(soak_status_due(&soak, 5));
    CHECK(!soak_status_due(&soak, 6));
}

static command_t type(const char *text){
    command_t last = COMMAND_NONE;
    for(; *text; text++){
        command_t got = soak_command(&soak, *text);
        if(got != COMMAND_NONE){
            last = got;
        }
    }
    return last;
}

static void test_commands(void){
    soak_init(&soak);
    CHECK_EQ_INT(type("d"), COMMAND_DUMP);
    CHECK_EQ_INT(type("ERASE"), COMMAND_ERASE);
    CHECK_EQ_INT(type("ERAS"), COMMAND_NONE);
    CHECK_EQ_INT(type("x"), COMMAND_NONE);
    CHECK_EQ_INT(type("E"), COMMAND_NONE);
    CHECK_EQ_INT(type("ERASE"), COMMAND_ERASE);
}

static void test_noise_on_the_line_never_erases(void){
    soak_init(&soak);
    for(int i = 0; i < 1000000; i++){
        CHECK(soak_command(&soak, (int)(rng() % 256)) != COMMAND_ERASE);
    }
}

int main(void){
    test_quiet_and_still_keeps_nothing();
    test_walking_keeps_everything();
    test_each_alert_keeps_ten_seconds();
    test_status_is_hourly_and_survives_the_wrap();
    test_commands();
    test_noise_on_the_line_never_erases();
    return harness_exit();
}

