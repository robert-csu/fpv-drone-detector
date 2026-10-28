# Pipeline demo for the course video (handout Section 6): capture -> no-drop
# SPSC ring buffer -> analysis -> storage, with the actuators as the output.
# Only the IMU exists until the RF boards arrive, so it is the one sensor
# flowing through; a second sensor would be another producer record type.
# Wiring per WIRING.md (IMU GPIO4/5, motor GPIO15, beeper GPIO14).
#
#   core 1  capture  : reads the IMU every 10 ms, writes a record into the ring
#   core 0  analysis : drains the ring, checks the sequence number, drives the
#                      beeper + motor (same rules as motion_buzz.py), appends
#                      every record to PIPE_LOG
#
# The ring is single-producer / single-consumer with no lock: only capture
# writes `head`, only analysis writes `tail`. A full ring would count a drop
# rather than overwrite or block; the run PASSes only if drops == 0, no
# sequence gaps, and the records read back from flash equal what was consumed.
# Run it again without RESET_LOG to show the earlier data is still on flash.
from machine import I2C, Pin, PWM
import _thread
import time
import math
import struct

DURATION_S = 30
RESET_LOG = False  # True = delete the old log first (fresh start)
STRESS = True  # analysis stalls 400 ms every 5 s so the ring visibly fills

PIPE_LOG = "pipe_log.bin"
SAMPLE_MS = 10
RING_SLOTS = 256  # power of two; 2.5 s of buffering at 100 Hz
SLOT_BYTES = 24
REC_FMT = "<IIhhhhhhB"  # seq, t_ms, ax ay az gx gy gz (raw), strength 0-255
REC_BYTES = struct.calcsize(REC_FMT)  # 21: the first 20 are the sensor record
CAL_SAMPLES = 100

ADDR = 0x68
PWR_MGMT_1 = 0x6B
ACCEL_XOUT_H = 0x3B
ACCEL_LSB_PER_G = 16384
GYRO_LSB_PER_DPS = 131
MOTOR_PIN = 15
BEEPER_PIN = 14
BEEP_HZ = 2400
BEEP_ON_MS = 70
BEEP_SLOW_MS, BEEP_FAST_MS = 800, 180  # beep period at weakest / strongest motion
GYRO_START_DPS = 15
ACCEL_START_G = 0.25
MIN_LEVEL = 0.35
SPINDOWN_MS = 300

i2c = I2C(0, sda=Pin(4), scl=Pin(5), freq=100_000)
motor = PWM(Pin(MOTOR_PIN), freq=20_000, duty_u16=0)
beeper = PWM(Pin(BEEPER_PIN), freq=BEEP_HZ, duty_u16=0)

ring = bytearray(RING_SLOTS * SLOT_BYTES)
ring_view = memoryview(ring)
# Free-running counters; slot = counter % RING_SLOTS. head is written only by
# capture, tail only by analysis.
head = 0
tail = 0
drops = 0  # records capture had to discard because the ring was full
i2c_errors = 0  # failed reads; these never get a sequence number
capture_done = False
max_fill = 0
beep_start = 0


def set_level(frac):
    motor.duty_u16(int(max(0.0, min(1.0, frac)) * 65535))


def set_beep(strength):
    if strength <= 0:
        beeper.duty_u16(0)
        return
    # Each beep is a fixed-length blip; strength only sets the gap before the
    # next one (slow when weak, fast when strong), so the rhythm stays steady.
    global beep_start
    now = time.ticks_ms()
    since = time.ticks_diff(now, beep_start)
    period = int(BEEP_SLOW_MS - (BEEP_SLOW_MS - BEEP_FAST_MS) * min(1.0, strength))
    if since >= period:
        beep_start = now
        since = 0
    if since < BEEP_ON_MS:
        beeper.freq(BEEP_HZ)
        beeper.duty_u16(32768)
    else:
        beeper.duty_u16(0)


def capture():
    """Core 1: fixed-rate IMU reads into the ring. Allocation-free per sample."""
    global head, drops, i2c_errors, capture_done
    raw = bytearray(14)
    seq = 0
    next_us = time.ticks_us()
    end = time.ticks_add(time.ticks_ms(), DURATION_S * 1000)
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        next_us = time.ticks_add(next_us, SAMPLE_MS * 1000)
        wait = time.ticks_diff(next_us, time.ticks_us())
        if wait > 0:
            time.sleep_us(wait)
        try:
            i2c.readfrom_mem_into(ADDR, ACCEL_XOUT_H, raw)
        except OSError:
            i2c_errors += 1
            continue
        if head - tail >= RING_SLOTS:
            drops += 1
            continue
        # raw is ax ay az temp gx gy gz big-endian; store without the temp word
        off = (head % RING_SLOTS) * SLOT_BYTES
        ax, ay, az, _, gx, gy, gz = struct.unpack(">hhhhhhh", raw)
        struct.pack_into("<IIhhhhhh", ring, off, seq, time.ticks_ms(), ax, ay, az, gx, gy, gz)
        seq += 1
        head += 1  # publish last: analysis only sees fully written slots
    capture_done = True


def previous_log_report():
    try:
        with open(PIPE_LOG, "rb") as f:
            n = f.seek(0, 2) // REC_BYTES
            if n:
                f.seek((n - 1) * REC_BYTES)
                last = struct.unpack(REC_FMT, f.read(REC_BYTES))
                print("Log from earlier runs: {} records, last seq {} at t={}ms".format(n, last[0], last[1]))
                return
    except OSError:
        pass
    print("Log from earlier runs: none")


def log_size():
    try:
        with open(PIPE_LOG, "rb") as f:
            return f.seek(0, 2)
    except OSError:
        return 0


def verify(start_size, expected):
    """Read this run's records back off flash. Returns (records, gaps)."""
    n = gaps = 0
    with open(PIPE_LOG, "rb") as f:
        f.seek(start_size)
        buf = bytearray(REC_BYTES)
        while f.readinto(buf) == REC_BYTES:
            if struct.unpack_from("<I", buf)[0] != n:
                gaps += 1
            n += 1
    return n, gaps


def analyse():
    """Core 0: drain the ring, check the sequence, drive actuators, store."""
    global tail, max_fill
    bias = [0.0, 0.0, 0.0]
    active = False
    off_at = time.ticks_ms()
    expect = 0
    seq_gaps = 0
    consumed = 0
    strongest = 0
    last_flush = time.ticks_ms()
    last_stall = time.ticks_ms()
    last_print = time.ticks_ms()
    stored = 0
    alerting = False
    quiet_since = 0
    rate = 0.0
    a = 1.0
    log = open(PIPE_LOG, "ab")
    try:
        while not (capture_done and tail == head):
            fill = head - tail
            if fill > max_fill:
                max_fill = fill
            if fill == 0:
                time.sleep_ms(1)
                continue
            if STRESS and consumed >= CAL_SAMPLES and time.ticks_diff(time.ticks_ms(), last_stall) > 5000:
                set_level(0)
                set_beep(0)
                time.sleep_ms(400)  # backlog builds, the ring must absorb it
                last_stall = time.ticks_ms()
                continue
            off = (tail % RING_SLOTS) * SLOT_BYTES
            seq, _, ax, ay, az, gx, gy, gz = struct.unpack_from("<IIhhhhhh", ring, off)
            if seq != expect:
                seq_gaps += 1
            expect = seq + 1
            consumed += 1

            strength = 0.0
            if consumed <= CAL_SAMPLES:
                # still-time gyro bias, taken through the same pipeline
                bias = [b + v / GYRO_LSB_PER_DPS / CAL_SAMPLES for b, v in zip(bias, (gx, gy, gz))]
                if consumed == CAL_SAMPLES:
                    print("Ready: move the IMU")
            else:
                rate = math.sqrt(sum((v / GYRO_LSB_PER_DPS - b) ** 2 for v, b in zip((gx, gy, gz), bias)))
                a = math.sqrt(ax * ax + ay * ay + az * az) / ACCEL_LSB_PER_G
                strength = (rate - GYRO_START_DPS) / 200
                # motor shake corrupts accel, so it only counts while quiet
                if not active and time.ticks_diff(time.ticks_ms(), off_at) > SPINDOWN_MS:
                    strength = max(strength, (abs(a - 1.0) - ACCEL_START_G) / 1.0)
                if active and strength <= 0:
                    off_at = time.ticks_ms()
                active = strength > 0
                set_level(0 if strength <= 0 else MIN_LEVEL + (1 - MIN_LEVEL) * min(1.0, strength))
                set_beep(strength)
                # log one ON per motion event; OFF only after 500 ms of quiet
                if strength > 0:
                    quiet_since = time.ticks_ms()
                    if not alerting:
                        alerting = True
                        print("[ALERT] ON  at seq {}  (beeper + motor firing)".format(seq))
                elif alerting and time.ticks_diff(time.ticks_ms(), quiet_since) > 500:
                    alerting = False
                    print("[ALERT] OFF at seq {}  (beeper + motor stopped)".format(seq))

            level = int(max(0.0, min(1.0, strength)) * 255)
            strongest = max(strongest, level)
            ring[off + 20] = level
            log.write(ring_view[off:off + REC_BYTES])
            tail += 1  # release the slot last

            now = time.ticks_ms()
            if time.ticks_diff(now, last_flush) > 1000:
                log.flush()
                last_flush = now
                print("[STORE] flushed to {}: {} records this run".format(PIPE_LOG, consumed))
            if time.ticks_diff(now, last_print) > 250:
                print("[PIPE] seq {:5d} | accel {:4.2f}g gyro {:6.1f}dps | strength {:3d} | "
                      "beep {} motor {:3d}% | ring {:3d}/{} | drops {} gaps {}".format(
                          seq, a, rate, level, "ON " if strength > 0 else "off",
                          int(100 * (MIN_LEVEL + (1 - MIN_LEVEL) * min(1.0, strength))) if strength > 0 else 0,
                          head - tail, RING_SLOTS, drops, seq_gaps))
                last_print = now
    finally:
        log.close()
        set_level(0)
        set_beep(0)
    return consumed, seq_gaps, strongest


try:
    if ADDR not in i2c.scan():
        print("IMU not found at 0x68: check the 4 IMU wires")
        raise SystemExit
    i2c.writeto_mem(ADDR, PWR_MGMT_1, b"\x00")
    time.sleep_ms(100)

    if RESET_LOG:
        try:
            import os
            os.remove(PIPE_LOG)
            print("Old log deleted")
        except OSError:
            pass
    previous_log_report()
    start_size = log_size()

    print("Calibrating ({} samples), keep the IMU still...".format(CAL_SAMPLES))
    _thread.start_new_thread(capture, ())
    consumed, seq_gaps, strongest = analyse()

    stored, stored_gaps = verify(start_size, consumed)
    print("\n--- pipeline accounting ---")
    print("captured (seq issued) : {}".format(consumed + drops))
    print("consumed by analysis  : {}".format(consumed))
    print("dropped by ring       : {}".format(drops))
    print("sequence gaps         : {}".format(seq_gaps))
    print("ring high-water mark  : {}/{}".format(max_fill, RING_SLOTS))
    print("I2C read errors       : {} (retried, never numbered)".format(i2c_errors))
    print("stored on flash       : {} records, {} gaps (read back from {})".format(stored, stored_gaps, PIPE_LOG))
    print("log file total        : {} records".format(log_size() // REC_BYTES))
    print("actuators triggered   : {}".format("yes (peak strength {}/255)".format(strongest) if strongest else "NO motion seen"))
    ok = drops == 0 and seq_gaps == 0 and stored_gaps == 0 and stored == consumed and consumed > CAL_SAMPLES
    print("RESULT: {}".format("PASS" if ok else "FAIL"))
finally:
    set_level(0)
    set_beep(0)
    motor.deinit()
    beeper.deinit()
    Pin(MOTOR_PIN, Pin.OUT, value=0)
    Pin(BEEPER_PIN, Pin.OUT, value=0)
