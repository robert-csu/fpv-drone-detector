# IMU + haptic motor together (TESTING.md Phase 2.3 self-interference, Phase 3).
# Wiring: GY-521 on GPIO4/5 (imu_check.py), motor driver on GPIO15
# (haptic_check.py). Part 1 checks the running motor doesn't corrupt IMU
# reads; part 2 buzzes harder the faster the board is rotated.
from machine import I2C, Pin, PWM
import time
import math
import struct

ADDR = 0x68
PWR_MGMT_1 = 0x6B
ACCEL_XOUT_H = 0x3B
ACCEL_LSB_PER_G = 16384
GYRO_LSB_PER_DPS = 131
MOTOR_PIN = 15

i2c = I2C(0, sda=Pin(4), scl=Pin(5), freq=100_000)
motor = PWM(Pin(MOTOR_PIN), freq=20_000, duty_u16=0)


def set_level(frac):
    motor.duty_u16(int(max(0.0, min(1.0, frac)) * 65535))


def read_all():
    raw = i2c.readfrom_mem(ADDR, ACCEL_XOUT_H, 14)
    ax, ay, az, _, gx, gy, gz = struct.unpack(">hhhhhhh", raw)
    return ([v / ACCEL_LSB_PER_G for v in (ax, ay, az)],
            [v / GYRO_LSB_PER_DPS for v in (gx, gy, gz)])


def sample(seconds):
    """Return (accel std in g, gyro std in deg/s, I2C errors) over the window."""
    mags, rates, errors = [], [], 0
    end = time.ticks_add(time.ticks_ms(), int(seconds * 1000))
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        try:
            a, g = read_all()
            mags.append(math.sqrt(sum(v * v for v in a)))
            rates.append(math.sqrt(sum(v * v for v in g)))
        except OSError:
            errors += 1
        time.sleep_ms(10)
    std = lambda xs: math.sqrt(sum((x - sum(xs) / len(xs)) ** 2 for x in xs) / len(xs)) if xs else float("nan")
    return std(mags), std(rates), errors


try:
    if ADDR not in i2c.scan():
        print("IMU not found at 0x68: check the 4 IMU wires")
        raise SystemExit
    i2c.writeto_mem(ADDR, PWR_MGMT_1, b"\x00")
    time.sleep_ms(100)

    print("Part 1: leave everything still on the table")
    time.sleep(1)
    off = sample(3)
    set_level(1.0)
    on = sample(3)
    set_level(0)
    print("  motor OFF: accel noise {:.4f} g, gyro noise {:.2f} dps, I2C errors {}".format(*off))
    print("  motor ON : accel noise {:.4f} g, gyro noise {:.2f} dps, I2C errors {}".format(*on))

    print("\nPart 2 (20s): rotate the IMU, faster = stronger buzz")
    end = time.ticks_add(time.ticks_ms(), 20_000)
    errors = 0
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        try:
            _, g = read_all()
        except OSError:
            errors += 1
            continue
        rate = math.sqrt(sum(v * v for v in g))
        # ERM stalls below ~30% duty, so map 30-250 deg/s onto 35-100%
        level = 0 if rate < 30 else 0.35 + 0.65 * min(1.0, (rate - 30) / 220)
        set_level(level)
        print("  rate {:6.1f} dps -> motor {:3d}%   err {}".format(rate, int(level * 100), errors))
        time.sleep_ms(100)
    print("Done.")
finally:
    set_level(0)
    motor.deinit()
    Pin(MOTOR_PIN, Pin.OUT, value=0)
