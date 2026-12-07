from machine import ADC
import array
import time

PIN = 26
VREF = 3.3
SLOPE_V_PER_DB = 0.0309
INTERCEPT_DBM = -74.7
N = 4000
WINDOW_MS = 500
COUNTDOWN_S = 5
BURST_MARGIN_V = 0.05
PHASES = (
    ("idle", 20, "Keep phones and laptops at least 2 m from the patch."),
    ("phone", 20, "Hold the phone running a 5GHz speed test against the patch."),
    ("idle2", 20, "Move the phone back away, at least 2 m."),
)

adc = ADC(PIN)
buf = array.array("H", bytes(2 * N))


def volts(raw):
    return raw * VREF / 65535


def dbm(v):
    return v / SLOPE_V_PER_DB + INTERCEPT_DBM


def capture():
    read = adc.read_u16
    b = buf
    t0 = time.ticks_us()
    for i in range(N):
        b[i] = read()
    return time.ticks_diff(time.ticks_us(), t0)


def window_stats(burst_level):
    us = capture()
    lo = 65535
    hi = 0
    total = 0
    above = 0
    for x in buf:
        total += x
        if x < lo:
            lo = x
        if x > hi:
            hi = x
        if x > burst_level:
            above += 1
    mean = total / N
    sq = 0.0
    for x in buf:
        d = x - mean
        sq += d * d
    sd = (sq / N) ** 0.5
    return mean, lo, hi, sd, above * 100 / N, N * 1000 / us


def countdown(name, secs, msg):
    print("# NEXT {}: {}".format(name, msg))
    for s in range(COUNTDOWN_S, 0, -1):
        print("# starting in {}".format(s))
        time.sleep(1)
    print("# GO {} for {} s".format(name, secs))


def run_phase(name, secs, start, burst_level):
    rows = []
    end = time.ticks_add(time.ticks_ms(), secs * 1000)
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        w0 = time.ticks_ms()
        mean, lo, hi, sd, burst, ksps = window_stats(burst_level)
        t = time.ticks_diff(time.ticks_ms(), start) / 1000
        v = volts(mean)
        print("{},{:.2f},{:.4f},{:.4f},{:.4f},{:.2f},{:.1f},{:.1f},{:.0f}".format(
            name, t, v, volts(lo), volts(hi), volts(sd) * 1000, dbm(v), burst, ksps))
        rows.append((v, volts(hi), volts(sd) * 1000, burst))
        wait = WINDOW_MS - time.ticks_diff(time.ticks_ms(), w0)
        if wait > 0:
            time.sleep_ms(wait)
    return rows


def summarize(rows):
    n = len(rows)
    means = [r[0] for r in rows]
    return {
        "mean": sum(means) / n,
        "peak": max(r[1] for r in rows),
        "drift_mv": (max(means) - min(means)) * 1000,
        "sd_mv": sum(r[2] for r in rows) / n,
        "burst": sum(r[3] for r in rows) / n,
    }


def check(name, ok, detail):
    print("# [{}] {}: {}".format("PASS" if ok else "FAIL", name, detail))
    return ok


def main():
    print("# rf_bringup_check GP{} N={} window_ms={}".format(PIN, N, WINDOW_MS))
    print("# burst_pct = % of samples above idle mean + {:.2f} V (0 during idle)".format(BURST_MARGIN_V))
    print("phase,t_s,mean_v,min_v,max_v,sd_mv,dbm,burst_pct,ksps")
    start = time.ticks_ms()
    burst_level = 65535
    s = {}
    for name, secs, msg in PHASES:
        countdown(name, secs, msg)
        s[name] = summarize(run_phase(name, secs, start, burst_level))
        if name == "idle":
            burst_level = int((s["idle"]["mean"] + BURST_MARGIN_V) * 65535 / VREF)

    print("# SUMMARY phase,mean_v,mean_dbm,peak_v,drift_mv,avg_sd_mv,avg_burst_pct")
    for name, _, _ in PHASES:
        r = s[name]
        print("# SUMMARY {},{:.4f},{:.1f},{:.4f},{:.1f},{:.2f},{:.1f}".format(
            name, r["mean"], dbm(r["mean"]), r["peak"], r["drift_mv"], r["sd_mv"], r["burst"]))

    idle, phone, idle2 = s["idle"], s["phone"], s["idle2"]
    mean_rise = dbm(phone["mean"]) - dbm(idle["mean"])
    peak_rise = dbm(phone["peak"]) - dbm(idle["peak"])
    top = max(idle["peak"], phone["peak"], idle2["peak"])
    check("not stuck", 0.05 < idle["mean"] < 3.2, "idle {:.3f} V".format(idle["mean"]))
    check("idle level", 0.3 < idle["mean"] < 1.2, "{:.3f} V, expect ~0.69".format(idle["mean"]))
    check("idle steady", idle["drift_mv"] < 50, "{:.1f} mV drift".format(idle["drift_mv"]))
    check("reacts to phone", mean_rise >= 1 or peak_rise >= 3,
          "mean +{:.1f} dB, peak +{:.1f} dB".format(mean_rise, peak_rise))
    check("returns to idle", abs(idle2["mean"] - idle["mean"]) < 0.05,
          "{:.3f} V vs {:.3f} V".format(idle2["mean"], idle["mean"]))
    check("safe for ADC", top < 3.0, "highest sample {:.3f} V".format(top))


main()
