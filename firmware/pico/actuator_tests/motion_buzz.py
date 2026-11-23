# Demo: buzz the motor and sound the beeper whenever the IMU moves. Faster
# motion = harder buzz and higher pitch. Wiring per WIRING.md (IMU GPIO4/5,
# motor GPIO15, beeper GPIO14).
# Runs for DURATION_S seconds (None = forever, e.g. when copied as main.py).
from machine import I2C, Pin, PWM
import time
import math
import struct

DURATION_S = 60
ADDR = 0x68
PWR_MGMT_1 = 0x6B
ACCEL_XOUT_H = 0x3B
ACCEL_LSB_PER_G = 16384
GYRO_LSB_PER_DPS = 131
MOTOR_PIN = 15
BEEPER_PIN = 14
BEEP_LOW_HZ, BEEP_HIGH_HZ = 2000, 2700  # pitch rises with motion strength
GYRO_START_DPS = 15  # ignore rotation slower than this (bias, hand tremor)
ACCEL_START_G = 0.25  # ignore shakes smaller than this
MIN_LEVEL = 0.35  # ERM motor stalls below roughly this duty
SPINDOWN_MS = 300  # motor keeps shaking the IMU this long after switching off

i2c = I2C(0, sda=Pin(4), scl=Pin(5), freq=100_000)
motor = PWM(Pin(MOTOR_PIN), freq=20_000, duty_u16=0)
beeper = PWM(Pin(BEEPER_PIN), freq=BEEP_LOW_HZ, duty_u16=0)


def set_level(frac):
    motor.duty_u16(int(max(0.0, min(1.0, frac)) * 65535))


def set_beep(strength):
    if strength <= 0:
        beeper.duty_u16(0)
        return
    beeper.freq(int(BEEP_LOW_HZ + (BEEP_HIGH_HZ - BEEP_LOW_HZ) * min(1.0, strength)))
    beeper.duty_u16(32768)  # 50% square wave = loudest for a passive buzzer


def read_all():
    raw = i2c.readfrom_mem(ADDR, ACCEL_XOUT_H, 14)
    ax, ay, az, _, gx, gy, gz = struct.unpack(">hhhhhhh", raw)
    return ([v / ACCEL_LSB_PER_G for v in (ax, ay, az)],
            [v / GYRO_LSB_PER_DPS for v in (gx, gy, gz)])


try:
    i2c.writeto_mem(ADDR, PWR_MGMT_1, b"\x00")
    time.sleep_ms(100)

    print("Calibrating, keep the IMU still...")
    bias = [0.0, 0.0, 0.0]
    for _ in range(100):
        _, g = read_all()
        bias = [b + v / 100 for b, v in zip(bias, g)]
        time.sleep_ms(10)
    print("Ready: move the IMU")

    active = False
    off_at = time.ticks_ms()
    start = time.ticks_ms()
    while DURATION_S is None or time.ticks_diff(time.ticks_ms(), start) < DURATION_S * 1000:
        try:
            a, g = read_all()
        except OSError:
            set_level(0)
            set_beep(0)
            time.sleep_ms(20)
            continue
        rate = math.sqrt(sum((v - b) ** 2 for v, b in zip(g, bias)))
        shake = abs(math.sqrt(sum(v * v for v in a)) - 1.0)
        # Each cue maps its threshold..full-scale onto 0..1; the stronger wins.
        # The motor shakes the IMU itself (running or spinning down), so shake
        # only counts while it's quiet; rotation, which it barely causes, always does
        strength = (rate - GYRO_START_DPS) / 200
        if not active and time.ticks_diff(time.ticks_ms(), off_at) > SPINDOWN_MS:
            strength = max(strength, (shake - ACCEL_START_G) / 1.0)
        if active and strength <= 0:
            off_at = time.ticks_ms()
        active = strength > 0
        set_level(0 if strength <= 0 else MIN_LEVEL + (1 - MIN_LEVEL) * min(1.0, strength))
        set_beep(strength)
        time.sleep_ms(20)
    print("Done.")
finally:
    set_level(0)
    set_beep(0)
    motor.deinit()
    beeper.deinit()
    Pin(MOTOR_PIN, Pin.OUT, value=0)
    Pin(BEEPER_PIN, Pin.OUT, value=0)
