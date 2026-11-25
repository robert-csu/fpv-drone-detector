# Pico W firmware: user stories

Updated 2026-11-25; simulated numbers are as of Sprint 4f.
Every test (unit, scenario, property, ...) names the story it covers (`US-n`);
`tests/TRACE.md` (not yet written) shows any story with no test. Numbers come
from CLAUDE.md, DESIGN.md and TESTING.md; anything marked **[TBD]** is a
placeholder to be fitted on real recordings (Phase 1/2) and is *not* a result.

Vocabulary: **sector** = one RF board (front = ADC0/GPIO26, back = ADC1/GPIO27).
**Block** = 10 ms of ADC samples. **Window** = 100 ms (10 blocks). **Confirm
window** = 3 s of sustained evidence before ALERT. **Absolute-level rule** =
signal at or above a fixed strong level. **Trend rule** = signal above a minimum
level whose 5 s least-squares slope is rising. **Duty / gap** = fraction of
samples above / at-or-below a threshold within a window. **Quiet level** = the 5th percentile of a window's samples, the level
between bursts, judged by the same rules as the window mean. **Baseline** = a slow
estimate of the ambient level of a sector. **Learning** = a strong static source
is being treated as possibly ambient (US-13).

## Constraints and decisions

- **No extra hardware and no buttons** (decided 2026-11-24). Only the existing
  sensors (2 patch antennas + LTC5582 detectors, MPU-6050), beeper and motor.
  So no polarization ratio, no band-split filters, no mute or acknowledge input.
- **Duty gate applies to both rules**, with two limits since Sprint 4d: strong steady signals need 95% duty, rising signals 75%.
- **Static strong sources are learned away**, conditionally (US-13), Sprint 4b.
- **Quiet pattern while learning**, not the full alert and not a silent window.
- Hardware physics limits that no software fixes: an energy detector adds
  powers, so a drone much weaker than a nearby static source is masked; a
  hovering drone present from power-on is indistinguishable from a camera.

## Civilian (wearer)

### US-1 Warn me when a drone's video link rises toward me
- Given a continuous 5.8 GHz signal whose power rises steadily (a dive)
- Then state reaches ALERT within the confirm window (3 s) once the trend rule qualifies (5 s of history, level above `MIN_DETECT_DBM10`, slope above `SLOPE_MIN_MDB_PER_S`) [all TBD]
- **Design target:** >= 16 s of warning for a 500 mW drone at 40 m/s (800 m)
- **Simulated (Sprint 4b, per-sector baselines, dive starting at 3000 m).** Model: free-space loss, signal power added to a flat floor at 0.69 V, placeholder thresholds. Not a measurement.

| Case | Alert range | Warning |
|---|---|---|
| 500 mW, 40 m/s | 780 m | 19.5 s |
| 500 mW, 30 m/s | 687 m | 22.9 s |
| 500 mW, 20 m/s | 592 m | 29.6 s |
| 10 dB stronger, 40 m/s | 1448 m | 36.2 s |
| 10 dB weaker, 40 m/s | 296 m | 7.4 s |
| 500 mW, 40 m/s, 2 dB fading | 800 m | 20.0 s |

- With 30% or 50% duty Wi-Fi around the wearer the 40 m/s warning is 18.9 s (Sprint 4c quiet level; it needs gaps of at least 5% in the Wi-Fi).
- **The 16 s target is exceeded in simulation (19.5 s) since Sprint 4f. This does not show the device meets it:** margins were tuned on simulated wobble and the signal model is unmeasured. Real numbers come from Sprint 16.
- Sprint 1's absolute-level rule alone never alerts in time on such a dive: it reaches -30 dBm at about 64 m, and the 3 s confirm needs about 120 m of travel.
- Regression guards are set in `scenario_dive.c`; they are not the design target.

- **Evidence counter (Sprint 4e):** a window that does not qualify takes 3 off the confirm count instead of resetting it. A dive whose link breaks every 2 s gets 14.5 s of warning (missed before); one broken window in 4 is still missed (simulation).

- **Wobble margin (Sprint 4f):** the margin a rising signal needs follows how much each sector normally wanders (1.2 to 4 dB). Slow 1-2 dB wobble gives 2-6 false alarms per hour (58-150 before), still above the <= 1 per hour target. Cost: next to a source that keeps swinging by 2 dB the dive warning is 7.8 s (simulation).

### US-2 Don't alarm me for ambient Wi-Fi
- Given bursty traffic (duty cycle 5, 20, 50, 90%) at any level up to saturation
- Then 0 ALERTs in each synthetic scenario
- **Duty gate:** the absolute-level rule requires 95% duty (`GAP_MAX_PERMILLE`), the trend rule 75% (`GAP_MAX_RISING_PERMILLE`), so a loud but bursty router next to the wearer does not alert
- On replayed ambient recordings: <= 1 false ALERT per hour (Phase 5 target) [validated only once recordings exist]
- Known limits, stated not hidden:
  - traffic above 95% duty passes the strict gate and looks like video: measured in Sprint 3, 97% duty at -10 dBm alerts, while 60% and 90% duty at -10 dBm and rising 50% duty traffic are stopped (simulation, not measurement)
  - a source about 80% busy or more that rises, such as when walking toward a router in a long download, alerts: 26 s of ALERT in Sprint 4d (simulation)
  - a sudden step to a moderate continuous level (a source switching on) looks like a rise: measured in Sprint 2, it alerts about 3 s after the step and clears once the step leaves the 5 s history
  - risk: a digital drone link below about 80% duty (irregular bursts) is missed; real duty cycles are unknown and need a borrowed digital-link test (TESTING.md Phase 2.4)

### US-3 Don't alarm me when I turn or walk
- Given a fixed source and a wearer turning (front/back power swap tracks gyro yaw)
- Then no ALERT
- Given RF power jitter that correlates with step energy
- Then the jitter is discounted before the slope is computed; no ALERT

### US-4 Still warn me if the drone shows up while I'm turning or walking
- Given a loud continuous signal that appears during a turn or while stepping
- Then ALERT still happens (possibly a little later); the IMU may lower confidence but must never veto an alert (TESTING.md Phase 4 "must-pass")
- "Appears" means novel: it rose above the baseline (US-13). A source present from power-on is the learning case.

### US-5 Tell me the difference between a threat and a broken sensor
- Given a sector output stuck near 0, railed, or variance below ADC noise for 5 consecutive windows
- Then that sector goes DEGRADED, the fault chirp (3 short chirps, not the threat pattern) sounds and repeats every 10 min [Q2]
- And the other sector and the IMU keep running; a DEGRADED sector never contributes to an ALERT
- And it recovers automatically when the signal returns to a normal range

### US-6 Alerts I notice and can't mistake
- ALERT -> beep (2.4 kHz) + haptic together; beep rate and haptic intensity rise with confidence
- Alert is non-directional (one pattern regardless of sector)
- After the signal is gone, ALERT clears only after hysteresis (>= 3 s of quiet) [TBD], not instantly
- Threat pattern, fault pattern and **learning pattern** are three distinguishable patterns
- **Learning pattern:** while a static strong source is being learned (US-13), an occasional chirp and no haptic buzz, lower severity than ALERT [exact pattern TBD in Sprint 5]

### US-7 Never silently lose data
- Over >= 60 s continuous run: 0 ring drops, 0 sequence gaps
- If a drop happens (consumer stalled, ring full): drop newest, count it, and mark the window invalid; an invalid window never counts toward the confirm window

### US-8 Keep working if the IMU fails
- Given IMU read failure (3 consecutive NACKs) or no IMU at boot
- Then reset-and-retry; after 5 s unrecovered: fusion off, RF-only, confirm window doubled (6 s), no hang
- US-4's must-pass behavior still holds in this mode

### US-9 Don't drain the battery
- Compute per 10 ms block < 10 ms with >= 2x margin (target on-device: < 5 ms, of which features measured at 3.2 ms in MicroPython-viper; C should be well under)
- Cores can idle between blocks; runtime estimate ~4.5 h on 1200 mAh (re-measured, not assumed)

### US-13 Don't keep alarming me about a source that was already there
Decision 2026-11-24: strong static sources (security camera, point-to-point link) are learned away, with no button or acknowledge input.
- **Baseline:** each sector keeps a slow estimate of its ambient level, initialized from the first second of valid windows after power-on, and marked provisional for `LEARN_MINUTES` [TBD]
- **Learning:** a source at or above the alert level that did not rise above the baseline (present at power-on, or arrived without a rise) produces the quiet learning pattern, not the full alert. The detector state stays ALERT with a `learning` flag set, so Sprint 1 and 2 tests keep their meaning.
- **Learned:** if the level stays within `BASELINE_BAND_DB` of the baseline for `LEARN_MINUTES` and nothing alerted in that time, the baseline is confirmed and the source stops alerting
- **After learning:** the full alert needs a rise of at least `BASELINE_MARGIN_DB` above the baseline (or the trend rule), not the absolute level
- **Latch:** a source that ever caused a full alert is not learned away for `LATCH_MINUTES` [TBD, placeholder 30]. Only the timer or a power cycle clears it, since there is no acknowledge input.
- **Never learn while WATCH or ALERT** is active for that source
- A drone arriving on top of a learned source alerts once it raises the total by `BASELINE_MARGIN_DB`. A drone much weaker than a nearby static source is masked until it is close: reported, not asserted.
- Known limits: a hovering drone present from power-on looks like a camera; walking toward a learned camera produces a rise and a false alarm (the IMU may lower confidence only, US-4)

## Tuner (me, fitting thresholds)

### US-10 Record and replay any run
- A run writes records (t_ms, front, back, accel xyz, gyro xyz, state) with CRC-16
- Host `replay` of the same log produces the same decisions as the Pico, bit for bit
- A log with a bad CRC or truncated tail is read up to the last good record

### US-11 Calibration and thresholds in one place
- ADC->dBm slope/intercept, floor margin, duty threshold, slope threshold, confirm/hysteresis times, learn and latch times are constants in one header (`core/config.h`); changing them needs no other edit
- Initial values are datasheet estimates (`P = V/0.0309 - 74.7`) and labeled as such

### US-12 Know whether a sensor board is alive
- A sign-of-life mode prints raw ADC and dBm per sector, with no alerting, so Phase 0 bring-up (step 6) can be done from the serial console
- Prints "no signal / stuck / railed" so a dead board is obvious

## Open questions (your call)
- **Q1 resolved (2026-11-24):** static strong source = learn it away, conditionally (US-13).
- **Q4 resolved (2026-11-24):** a constant strong signal alerts via the absolute-level rule, quietly (learning pattern) until it is learned; a full alert needs novelty or a trend.
- **Q2** Should fault chirps repeat every 10 min (DESIGN.md) or only at fault onset and recovery?
- **Q3** After ALERT clears, should there be a short "all clear" cue, or silence?
- **Q5** Values for `LEARN_MINUTES`, `BASELINE_BAND_DB`, `BASELINE_MARGIN_DB`, `LATCH_MINUTES`, `DUTY_MIN`: placeholders until fitted on real recordings (Sprint 16).
- **Q6** The exact learning pattern (chirp spacing, any haptic at all): settled in Sprint 5.
