from machine import ADC, Pin, PWM
import array
import time

TEST = "match"

VREF = 3.3
SLOPE_V_PER_DB = 0.0309
INTERCEPT_DBM = -74.7
N = 2000
WINDOW_MS = 500
COUNTDOWN_S = 8
BURST_MARGIN_V = 0.05
BEEPER_PIN = 14
MOTOR_PIN = 15
BEEPER_HZ = 2400
CUES = True

AWAY = "Phones and laptops at least 2 m away (or in airplane mode)."
TESTS = {
    "match": (
        ("idle", 15, AWAY, ""),
        ("phone_front", 20, "Phone uploading, 30 cm straight in front of the FRONT patch.", ""),
        ("phone_rear", 20, "Same phone, same 30 cm, straight in front of the REAR patch.", ""),
        ("idle2", 15, AWAY, ""),
    ),
    "sweep": (
        ("idle", 15, AWAY, ""),
        ("d0.3m", 20, "Phone uploading, 0.3 m in front of the FRONT patch.", ""),
        ("d1m", 20, "Phone uploading, 1 m in front of the FRONT patch.", ""),
        ("d2m", 20, "Phone uploading, 2 m in front of the FRONT patch.", ""),
        ("d4m", 20, "Phone uploading, 4 m in front of the FRONT patch.", ""),
        ("idle2", 15, AWAY, ""),
    ),
    "sat": (
        ("idle", 10, AWAY, ""),
        ("touch_front", 15, "Phone uploading, pressed flat on the FRONT patch.", ""),
        ("touch_rear", 15, "Phone uploading, pressed flat on the REAR patch.", ""),
        ("idle2", 10, AWAY, ""),
    ),
    "self": (
        ("idle", 15, AWAY + " Actuators off.", ""),
        ("beeper", 15, "Beeper on, hands off.", "b"),
        ("motor", 15, "Motor on, hands off.", "m"),
        ("both", 15, "Beeper and motor on, hands off.", "bm"),
        ("idle2", 15, "Actuators off.", ""),
    ),
    "free": (
        ("idle", 15, AWAY, ""),
        ("free", 60, "Do whatever you are testing. Note what you did and when.", ""),
    ),
}

adc_f = ADC(26)
adc_r = ADC(27)
buf_f = array.array("H", bytes(2 * N))
buf_r = array.array("H", bytes(2 * N))
beeper = PWM(Pin(BEEPER_PIN))
beeper.freq(BEEPER_HZ)
beeper.duty_u16(0)
motor = Pin(MOTOR_PIN, Pin.OUT, value=0)


def actuators(mode):
    beeper.duty_u16(32768 if "b" in mode else 0)
    motor.value(1 if "m" in mode else 0)


def volts(raw):
    return raw * VREF / 65535


def dbm(v):
    return v / SLOPE_V_PER_DB + INTERCEPT_DBM


def capture():
    rf = adc_f.read_u16
    rr = adc_r.read_u16
    bf = buf_f
    br = buf_r
    t0 = time.ticks_us()
    for i in range(N):
        bf[i] = rf()
        br[i] = rr()
    return time.ticks_diff(time.ticks_us(), t0)


def stats(b, burst_level):
    lo = 65535
    hi = 0
    total = 0
    above = 0
    for x in b:
        total += x
        if x < lo:
            lo = x
        if x > hi:
            hi = x
        if x > burst_level:
            above += 1
    mean = total / N
    sq = 0.0
    for x in b:
        d = x - mean
        sq += d * d
    return (volts(mean), volts(lo), volts(hi), volts((sq / N) ** 0.5) * 1000, above * 100 / N)


def chirp(count, on_ms, off_ms):
    for _ in range(count):
        beeper.duty_u16(32768)
        time.sleep_ms(on_ms)
        beeper.duty_u16(0)
        time.sleep_ms(off_ms)


def countdown(number, name, secs, msg):
    print("# NEXT step {} {} ({} s): {}".format(number, name, secs, msg))
    t0 = time.ticks_ms()
    if CUES:
        chirp(number, 150, 250)
    for s in range(COUNTDOWN_S, 0, -1):
        print("# starting in {}".format(s))
        wait = (COUNTDOWN_S - s + 1) * 1000 - time.ticks_diff(time.ticks_ms(), t0)
        if s == 1 and CUES:
            wait -= 600
        if wait > 0:
            time.sleep_ms(wait)
    if CUES:
        chirp(1, 600, 0)
    print("# GO {}".format(name))


def run_step(name, secs, start, levels):
    rows = []
    end = time.ticks_add(time.ticks_ms(), secs * 1000)
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        w0 = time.ticks_ms()
        us = capture()
        f = stats(buf_f, levels[0])
        r = stats(buf_r, levels[1])
        t = time.ticks_diff(time.ticks_ms(), start) / 1000
        print("{},{:.2f},{:.4f},{:.4f},{:.4f},{:.2f},{:.1f},{:.4f},{:.4f},{:.4f},{:.2f},{:.1f},{:.1f},{:.0f}".format(
            name, t, f[0], f[1], f[2], f[3], f[4], r[0], r[1], r[2], r[3], r[4],
            dbm(f[0]) - dbm(r[0]), 2 * N * 1000 / us))
        rows.append((f, r))
        wait = WINDOW_MS - time.ticks_diff(time.ticks_ms(), w0)
        if wait > 0:
            time.sleep_ms(wait)
    return rows


def summarize(rows):
    out = []
    for ch in (0, 1):
        s = [row[ch] for row in rows]
        n = len(s)
        means = [x[0] for x in s]
        out.append({
            "mean": sum(means) / n,
            "floor": sum(x[1] for x in s) / n,
            "peak": max(x[2] for x in s),
            "drift_mv": (max(means) - min(means)) * 1000,
            "sd_mv": sum(x[3] for x in s) / n,
            "burst": sum(x[4] for x in s) / n,
        })
    return out


def check(name, ok, detail):
    print("# [{}] {}: {}".format("PASS" if ok else "FAIL", name, detail))


def rise(s, idle, ch):
    return dbm(s[ch]["mean"]) - dbm(idle[ch]["mean"])


def verdicts(test, steps, s):
    idle = s["idle"]
    top = max(max(s[n][0]["peak"], s[n][1]["peak"]) for n in steps)
    for ch, label in ((0, "front"), (1, "rear")):
        m = idle[ch]["mean"]
        check(label + " wired", 0.3 < m < 1.2, "idle {:.3f} V, floor {:.3f} V".format(m, idle[ch]["floor"]))
    check("safe for ADC", top < 3.0, "highest sample {:.3f} V".format(top))
    for ch, label in ((0, "front"), (1, "rear")) if "idle2" in s else ():
        a, b = idle[ch]["mean"], s["idle2"][ch]["mean"]
        check(label + " returns to idle", abs(a - b) < 0.05, "{:.3f} V vs {:.3f} V".format(b, a))

    if test == "match":
        ff = rise(s["phone_front"], idle, 0)
        fr = rise(s["phone_front"], idle, 1)
        rr = rise(s["phone_rear"], idle, 1)
        rf = rise(s["phone_rear"], idle, 0)
        check("front sees front phone", ff >= 1, "front {:+.1f} dB, rear {:+.1f} dB".format(ff, fr))
        check("rear sees rear phone", rr >= 1, "rear {:+.1f} dB, front {:+.1f} dB".format(rr, rf))
        check("front/back bearing", ff > fr and rr > rf, "facing board is the stronger one in both steps")
        check("boards match", abs(ff - rr) < 3, "front {:+.1f} dB vs rear {:+.1f} dB, diff {:.1f} dB".format(ff, rr, ff - rr))
    elif test == "sweep":
        names = [n for n in steps if n.startswith("d")]
        rises = [rise(s[n], idle, 0) for n in names]
        detail = ", ".join("{} {:+.1f} dB".format(n, r) for n, r in zip(names, rises))
        check("falls with distance", all(a >= b for a, b in zip(rises, rises[1:])), detail)
        seen = [n for n, r in zip(names, rises) if r >= 1]
        print("# farthest step with >= 1 dB mean rise: {}".format(seen[-1] if seen else "none"))
    elif test == "sat":
        for n, ch, label in (("touch_front", 0, "front"), ("touch_rear", 1, "rear")):
            check(label + " clips cleanly", s[n][ch]["peak"] < 3.0 and rise(s[n], idle, ch) > 0,
                  "peak {:.3f} V, mean {:+.1f} dB".format(s[n][ch]["peak"], rise(s[n], idle, ch)))
    elif test == "self":
        for n in ("beeper", "motor", "both"):
            for ch, label in ((0, "front"), (1, "rear")):
                shift = (s[n][ch]["floor"] - idle[ch]["floor"]) * 1000
                check("{} floor steady with {}".format(label, n), abs(shift) < 10,
                      "floor shift {:+.1f} mV, mean {:+.1f} dB".format(shift, rise(s[n], idle, ch)))


def run(test=TEST):
    steps = TESTS[test]
    print("# rf_dual_check test={} N={} per channel window_ms={}".format(test, N, WINDOW_MS))
    print("# f_ = front GP26, r_ = rear GP27, fr_db = front minus rear (dB)")
    print("# burst_pct = % of samples above that channel's idle mean + {:.2f} V (0 during idle)".format(BURST_MARGIN_V))
    print("step,t_s,f_mean_v,f_min_v,f_max_v,f_sd_mv,f_burst_pct,r_mean_v,r_min_v,r_max_v,r_sd_mv,r_burst_pct,fr_db,ksps")
    start = time.ticks_ms()
    levels = [65535, 65535]
    s = {}
    try:
        for number, (name, secs, msg, act) in enumerate(steps, 1):
            countdown(number, name, secs, msg)
            actuators(act)
            s[name] = summarize(run_step(name, secs, start, levels))
            actuators("")
            if name == "idle":
                levels = [int((s["idle"][ch]["mean"] + BURST_MARGIN_V) * 65535 / VREF) for ch in (0, 1)]
        if CUES:
            chirp(3, 80, 80)
    finally:
        actuators("")

    print("# SUMMARY step,ch,mean_v,mean_dbm,floor_v,peak_v,drift_mv,avg_sd_mv,avg_burst_pct,rise_db")
    for name, _, _, _ in steps:
        for ch, label in ((0, "front"), (1, "rear")):
            r = s[name][ch]
            print("# SUMMARY {},{},{:.4f},{:.1f},{:.4f},{:.4f},{:.1f},{:.2f},{:.1f},{:+.1f}".format(
                name, label, r["mean"], dbm(r["mean"]), r["floor"], r["peak"], r["drift_mv"], r["sd_mv"], r["burst"],
                rise(s[name], s["idle"], ch)))
    verdicts(test, [n for n, _, _, _ in steps], s)


if __name__ == "__main__":
    run()
