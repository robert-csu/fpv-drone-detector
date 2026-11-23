# Pico W firmware: user stories

DRAFT for review. Every test (unit, scenario, property, ...) names the story
it covers (`US-n`); `tests/TRACE.md` shows any story with no test. Numbers come
from CLAUDE.md, DESIGN.md and TESTING.md; anything marked **[TBD]** is a
placeholder to be fitted on real recordings (Phase 1/2) and is *not* a result.

Vocabulary: **sector** = one RF board (front = ADC0/GPIO26, back = ADC1/GPIO27).
**Block** = 10 ms of ADC samples. **Window** = 100 ms (10 blocks). **Confirm
window** = 3 s of sustained evidence before ALERT. **Absolute-level alert** =
signal above a fixed strong level regardless of trend.

## Civilian (wearer)

### US-1 Warn me when a drone's video link rises toward me
- Given a continuous 5.8 GHz signal whose power rises steadily (a dive)
- Then state reaches ALERT no later than the confirm window (3 s) after the signal is first distinguishable from the floor + margin [TBD margin]
- And the dive profile leaves >= 16 s of the 20 s budget (equivalent range >= 640 m at 40 m/s after the 3 s confirm; 800 m is the design target)
- And it alerts for 25 mW, 200 mW and 500 mW equivalent powers, at 20, 40 m/s

### US-2 Don't alarm me for ambient Wi-Fi
- Given bursty traffic (duty cycle 5, 20, 50, 90%) at any level up to saturation
- Then 0 ALERTs in each synthetic scenario
- And on replayed ambient recordings: <= 1 false ALERT per hour (Phase 5 target) [validated only once recordings exist]
- Known limit: 90% duty video-like traffic at high level may be indistinguishable; stated, not hidden (see open question Q1)

### US-3 Don't alarm me when I turn or walk
- Given a fixed source and a wearer turning (front/back power swap tracks gyro yaw)
- Then no ALERT
- Given RF power jitter that correlates with step energy
- Then the jitter is discounted before the slope is computed; no ALERT

### US-4 Still warn me if the drone shows up while I'm turning or walking
- Given a loud continuous signal that appears during a turn or while stepping
- Then ALERT still happens (possibly a little later); the IMU may lower confidence but must never veto an absolute-level alert (TESTING.md Phase 4 "must-pass")

### US-5 Tell me the difference between a threat and a broken sensor
- Given a sector output stuck near 0, railed, or variance below ADC noise for 5 consecutive windows
- Then that sector goes DEGRADED, the fault chirp (3 short chirps, not the threat pattern) sounds and repeats every 10 min
- And the other sector and the IMU keep running; a DEGRADED sector never contributes to an ALERT
- And it recovers automatically when the signal returns to a normal range

### US-6 Alerts I notice and can't mistake
- ALERT -> beep (2.4 kHz) + haptic together; beep rate and haptic intensity rise with confidence
- Alert is non-directional (one pattern regardless of sector)
- After the signal is gone, ALERT clears only after hysteresis (>= 3 s of quiet) [TBD], not instantly
- Threat pattern and fault pattern are distinguishable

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

## Tuner (me, fitting thresholds)

### US-10 Record and replay any run
- A run writes records (t_ms, front, back, accel xyz, gyro xyz, state) with CRC-16
- Host `replay` of the same log produces the same decisions as the Pico, bit for bit
- A log with a bad CRC or truncated tail is read up to the last good record

### US-11 Calibration and thresholds in one place
- ADC->dBm slope/intercept, floor margin, duty threshold, slope threshold, confirm/hysteresis times are constants in one header; changing them needs no other edit
- Initial values are datasheet estimates (`P = V/0.0309 - 74.7`) and labeled as such

### US-12 Know whether a sensor board is alive
- A sign-of-life mode prints raw ADC and dBm per sector, with no alerting, so Phase 0 bring-up (step 6) can be done from the serial console
- Prints "no signal / stuck / railed" so a dead board is obvious

## Open questions (your call)
- **Q1** A *stationary* strong 5.8 GHz source (security camera, PtP link): ALERT or documented limitation? TESTING.md currently says limitation. Draft assumes limitation; a continuous strong constant source that never changes should not alert forever (needs a "static source" rule, which is a US-2 scenario below).
- **Q2** Should fault chirps repeat every 10 min (DESIGN.md) or only at fault onset and recovery?
- **Q3** After ALERT clears, should there be a short "all clear" cue, or silence?
- **Q4** Must the device alert on a *constant-power, non-rising* strong signal (drone hovering close, or already very close)? Draft: yes via absolute-level rule (US-4 says "absolute-level alert"), so US-1's rising slope is not the only trigger. This conflicts with Q1 unless the absolute level is high enough (close range only). The threshold value is [TBD].
