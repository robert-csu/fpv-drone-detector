#include "alert_out.h"

#include "hardware/clocks.h"
#include "hardware/pwm.h"
#include "pico/stdlib.h"

#define BEEPER_PIN 14
#define MOTOR_PIN 15
#define BEEP_HZ 2400u
#define CLOCK_DIVIDER 16u

static uint16_t beep_half;

void alert_out_init(void){
    gpio_init(MOTOR_PIN);
    gpio_set_dir(MOTOR_PIN, GPIO_OUT);
    gpio_put(MOTOR_PIN, false);

    gpio_set_function(BEEPER_PIN, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(BEEPER_PIN);
    uint32_t period = clock_get_hz(clk_sys) / CLOCK_DIVIDER / BEEP_HZ;
    pwm_set_clkdiv_int_frac(slice, CLOCK_DIVIDER, 0);
    pwm_set_wrap(slice, (uint16_t)(period - 1));
    beep_half = (uint16_t)(period / 2);
    pwm_set_gpio_level(BEEPER_PIN, 0);
    pwm_set_enabled(slice, true);
}

void alert_out_set(int motor, int beeper){
    gpio_put(MOTOR_PIN, motor != 0);
    pwm_set_gpio_level(BEEPER_PIN, beeper ? beep_half : 0);
}
