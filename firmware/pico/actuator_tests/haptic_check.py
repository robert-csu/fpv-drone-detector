# Haptic motor driver check for the Pico W (PARTS.md alerting driver).
# Run with mpremote/Thonny. Wiring: GPIO15 (pin 20) -> 1k -> S8050 base,
# emitter -> GND (pin 18), collector -> motor blue, motor red -> VSYS (pin 39),
# 1N4001 across the motor with the stripe on the VSYS side.
from machine import Pin, PWM
import time

MOTOR_PIN = 15
PWM_FREQ = 20_000  # above hearing, so the motor doesn't whine

motor = PWM(Pin(MOTOR_PIN), freq=PWM_FREQ, duty_u16=0)


def set_level(frac):
    motor.duty_u16(int(max(0.0, min(1.0, frac)) * 65535))


def pulse(on_ms, off_ms, level=1.0):
    set_level(level)
    time.sleep_ms(on_ms)
    set_level(0)
    time.sleep_ms(off_ms)


try:
    print("1. Single 0.5s pulse at full strength")
    pulse(500, 1500)

    print("2. Ramp 0 -> 100% over 4s (note the % where it starts spinning)")
    for pct in range(0, 101, 10):
        print("   {}%".format(pct))
        set_level(pct / 100)
        time.sleep_ms(400)
    set_level(0)
    time.sleep_ms(1500)

    print("3. Fixed levels: 40%, 70%, 100% (should feel clearly different)")
    for level in (0.4, 0.7, 1.0):
        print("   {}%".format(int(level * 100)))
        pulse(1000, 700, level)

    print("4. Alert pattern: 3 bursts of 3 quick buzzes")
    for _ in range(3):
        for _ in range(3):
            pulse(120, 100)
        time.sleep_ms(500)

    print("Done.")
finally:
    set_level(0)
    motor.deinit()
    Pin(MOTOR_PIN, Pin.OUT, value=0)
