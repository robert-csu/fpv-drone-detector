# GY-521 / MPU-6050 bring-up check for the Pico W (TESTING.md Phase 3.1).
# Run from Thonny (MicroPython on the Pico). Wiring: VCC->3V3(OUT) pin 36,
# GND->pin 38, SDA->GPIO4 pin 6, SCL->GPIO5 pin 7.
from machine import I2C, Pin
import time
import math
import struct

SDA, SCL = 4, 5
ADDR = 0x68              # 0x69 if AD0 is pulled high
PWR_MGMT_1 = 0x6B
WHO_AM_I = 0x75
ACCEL_XOUT_H = 0x3B      # accel(6) temp(2) gyro(6), all big-endian int16
ACCEL_LSB_PER_G = 16384  # default +-2g
GYRO_LSB_PER_DPS = 131   # default +-250 deg/s

i2c = I2C(0, sda=Pin(SDA), scl=Pin(SCL), freq=100_000)


def step(name, ok, detail=""):
    print("[{}] {} {}".format("PASS" if ok else "FAIL", name, detail))
    return ok


def read_all():
    raw = i2c.readfrom_mem(ADDR, ACCEL_XOUT_H, 14)
    ax, ay, az, t, gx, gy, gz = struct.unpack(">hhhhhhh", raw)
    return ([v / ACCEL_LSB_PER_G for v in (ax, ay, az)],
            t / 340 + 36.53,
            [v / GYRO_LSB_PER_DPS for v in (gx, gy, gz)])


# 1. Is anything answering on the bus?
found = i2c.scan()
if not step("I2C scan", ADDR in found, "found {}".format([hex(a) for a in found])):
    print("  Nothing at 0x68: check VCC/GND, SDA<->GPIO4, SCL<->GPIO5, solder joints.")
    raise SystemExit

# 2. Is it the right chip? Genuine MPU-6050 = 0x68; clones often 0x70/0x72/0x98.
who = i2c.readfrom_mem(ADDR, WHO_AM_I, 1)[0]
step("WHO_AM_I", who in (0x68, 0x70, 0x72, 0x98), hex(who))

# 3. Wake it (powers up asleep) and confirm the write stuck.
i2c.writeto_mem(ADDR, PWR_MGMT_1, b"\x00")
time.sleep_ms(100)
step("Wake", i2c.readfrom_mem(ADDR, PWR_MGMT_1, 1)[0] == 0x00)

# 4. Static check: leave the board flat and still for 2 seconds.
print("Hold the board flat and still...")
n, acc, gyr, temps = 200, [[], [], []], [[], [], []], []
for _ in range(n):
    a, t, g = read_all()
    for i in range(3):
        acc[i].append(a[i])
        gyr[i].append(g[i])
    temps.append(t)
    time.sleep_ms(10)

mean = lambda xs: sum(xs) / len(xs)
std = lambda xs: math.sqrt(mean([(x - mean(xs)) ** 2 for x in xs]))
a_mean = [mean(x) for x in acc]
g_mean = [mean(x) for x in gyr]
a_mag = math.sqrt(sum(v * v for v in a_mean))

step("|accel| ~ 1g", 0.9 < a_mag < 1.1, "{:.3f} g  (x,y,z = {:.2f}, {:.2f}, {:.2f})".format(a_mag, *a_mean))
step("Gyro bias small", all(abs(v) < 10 for v in g_mean), "{:.2f}, {:.2f}, {:.2f} deg/s".format(*g_mean))
step("Readings not stuck", all(std(x) > 0 for x in acc + gyr), "(a frozen axis = dead data)")
step("Temperature sane", 10 < mean(temps) < 50, "{:.1f} C".format(mean(temps)))

# 5. Live stream: rotate each axis to vertical (that axis should read ~ +-1g),
#    spin it (gyro should respond), and wiggle the wires (watch for errors).
print("\nStreaming. Tilt/rotate the board and wiggle the wires. Ctrl+C to stop.")
errors = 0
while True:
    try:
        a, t, g = read_all()
        print("a[g] {:+.2f} {:+.2f} {:+.2f}   g[dps] {:+7.1f} {:+7.1f} {:+7.1f}   err {}".format(*(a + g + [errors])))
    except OSError as e:
        errors += 1
        print("I2C error:", e, "(intermittent = cold joint or loose wire)")
    time.sleep_ms(100)
