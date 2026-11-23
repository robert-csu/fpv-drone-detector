# Beeper driver check + IMU self-interference (TESTING.md Phase 2.3).
# Wiring: GPIO14 (pin 19) -> 1k -> S8050 base, emitter -> GND, collector ->
# beeper -, beeper + -> VSYS, 1N4001 across the beeper (stripe on VSYS).
# IMU on GPIO4/5 as in imu_check.py.
from machine import I2C, Pin, PWM
import time
import math
import struct

BEEPER_PIN = 14
ADDR = 0x68
PWR_MGMT_1 = 0x6B
ACCEL_XOUT_H = 0x3B

beeper = PWM(Pin(BEEPER_PIN), freq=2300, duty_u16=0)
i2c = I2C(0, sda=Pin(4), scl=Pin(5), freq=100_000)


def tone(freq, ms, gap_ms=0):
    beeper.freq(freq)
    beeper.duty_u16(32768)  # 50% square wave = loudest for a passive buzzer
    time.sleep_ms(ms)
    beeper.duty_u16(0)
    time.sleep_ms(gap_ms)


def imu_errors(seconds):
    errors = reads = 0
    end = time.ticks_add(time.ticks_ms(), int(seconds * 1000))
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        try:
            struct.unpack(">hhhhhhh", i2c.readfrom_mem(ADDR, ACCEL_XOUT_H, 14))
        except OSError:
            errors += 1
        reads += 1
        time.sleep_ms(10)
    return errors, reads


try:
    print("1. Tones: 2000, 2300, 2700 Hz (find the loudest)")
    for f in (2000, 2300, 2700):
        print("   {} Hz".format(f))
        tone(f, 700, 500)

    print("2. Alert pattern: 3 quick beeps, twice")
    for _ in range(2):
        for _ in range(3):
            tone(2300, 100, 100)
        time.sleep_ms(500)

    if ADDR in i2c.scan():
        i2c.writeto_mem(ADDR, PWR_MGMT_1, b"\x00")
        time.sleep_ms(100)
        print("3. IMU interference: 3s silent, then 3s continuous tone")
        print("   beeper OFF: I2C errors {} / {}".format(*imu_errors(3)))
        beeper.freq(2300)
        beeper.duty_u16(32768)
        print("   beeper ON : I2C errors {} / {}".format(*imu_errors(3)))
        beeper.duty_u16(0)
    else:
        print("3. Skipped: IMU not found at 0x68")
    print("Done.")
finally:
    beeper.duty_u16(0)
    beeper.deinit()
    Pin(BEEPER_PIN, Pin.OUT, value=0)
