# Traceability and coverage

Measured 2026-11-26 on the host. Stories are in `../USER_STORIES.md`. All
results are from synthetic input; nothing here has run on a Pico.

Unit tests are `unit/test_*.c`, scenarios are `scenarios/scenario_*.c`; the
prefixes are left out below.

## Stories to tests

| Story | Scenarios | Unit tests | Not covered |
|---|---|---|---|
| US-1 warn on approach | `dive`, `digital`, `dropouts`, `quiet`, `drift`, `strong_signal`, `signal_appears`, `noise_floor`, `adc_offset`, `soak` | `trend`, `trend_diff`, `detect_trend`, `detect_level`, `detect_skeleton`, `detect_constant`, `detect_evidence`, `detect_meta`, `detect_random`, `calib`, `calib_diff` | real detection range |
| US-2 no Wi-Fi false alarms | `wifi`, `wifi_sweep`, `wobble` | `detect_gate`, `detect_gate_property`, `detect_rising_gap`, `detect_quiet`, `histogram`, `features`, `features_random`, `window`, `window_gap`, `baseline`, `detect_baseline`, `detect_offset`, `duty_threshold`, `wobble`, `detector_wobble`, `power` | real ambient recordings; city walking |
| US-3 turning and walking | `motion_rf`, `imu_hard`, `fusion` | `imu_yaw`, `imu_motion`, `imu_edges`, `fusion` | real IMU recordings; step-rhythm RF jitter |
| US-4 drone during motion | `fusion`, `fusion_hard` | `fusion` | |
| US-5 broken sensor | `power_on` | `health`, `detect_health`, `pattern` | real unplugged and stuck boards; the chirp wiring in `main.c` |
| US-6 alerts | `tiers` | `alert`, `pattern`, `detect_report`, `detect_report_quiet` | what the outputs feel and sound like |
| US-7 no silent loss | | `blocks`, `window_builder`, `record`, `logfmt` | real lost blocks (Sprint 15) |
| US-8 IMU failure | `imu_failure` | `imu_health`, `detect_confirm` | no-hang with a real I2C bus |
| US-9 battery and timing | | | **no test**: needs the Pico |
| US-10 record and replay | | `record`, `logfmt`, `soak`, `../replay_skeleton_test.sh` | flash driver; exact replay of a dumped log |
| US-11 thresholds in one place | | `requirements` | no audit for stray literal thresholds |
| US-12 board alive | | `health` | no sign-of-life mode |
| US-13 static sources | `tiers`, `power_on` | `alert` | |

`selftest/` checks the test harness itself. The drivers and `app/main.c` have
no host tests; the check on them is that the Pico build succeeds.

## Coverage of `core/` (gcov, all tests plus the replay checks)

| File | Lines | Branches |
|---|---|---|
| alert.c | 100% (50/50) | 97.4% (37/38) |
| baseline.c | 100% (22/22) | 100% (8/8) |
| blocks.c | 100% (11/11) | 100% (4/4) |
| calib.c | 100% (10/10) | 100% (4/4) |
| detect.c | 100% (122/122) | 98.9% (86/87) |
| features.c | 96.8% (61/63) | 92.1% (35/38) |
| fusion.c | 100% (43/43) | 100% (38/38) |
| health.c | 95.8% (46/48) | 95.7% (22/23) |
| imu_feat.c | 100% (108/108) | 96.1% (73/76) |
| imu_health.c | 100% (40/40) | 92.1% (35/38) |
| logfmt.c | 100% (106/106) | **87.5%** (35/40) |
| pattern.c | 100% (20/20) | 100% (8/8) |
| record.c | 100% (8/8) | **75.0%** (3/4) |
| soak.c | 100% (25/25) | 100% (12/12) |
| trend.c | 100% (21/21) | 100% (10/10) |
| window.c | 100% (43/43) | 100% (14/14) |
| wobble.c | 100% (41/41) | 100% (18/18) |
| **total** | **99.5%** (777/781) | **96.1%** (442/460) |

The sprint target was 100% of lines and at least 90% of branches. Branches are
met overall but not in `logfmt.c` or `record.c`; 4 lines are never run.

## What is not covered, and why

**Cannot happen (defensive code):**
- `alert.c` `!alert->silenced` in `wanted_tier`: the caller returns earlier when silenced, so the check is redundant.
- `detect.c` slope calculation failing: the history is always 50 long there.
- `record.c` `snprintf` returning a negative value.
- `features.c` histogram bin saturating: a window holds 25000 samples, under the 65535 limit.
- `features.c` percentile loop running off the end (and the `return` after it): needs a percentile above 100%.

**Could be tested, and is not:**
- `features.c` percentile of 0 (`need == 0`).
- `health.c` name of an invalid reason.
- `logfmt.c`: an entry with a correct checksum but an unknown type, unknown boot or event names, and a text buffer that is too small.
- `imu_feat.c`: an accelerometer reading all zeros at the first sample, and the vibration counter at its limit.
- `imu_feat.c` and `imu_health.c`: some combinations inside compound conditions.

## How to repeat the measurement
Build each `core/*.c` with `gcc --coverage`, link every test and `tools/replay.c`
against those objects, run them all, then run `gcov -b` on `core/*.c`. There is
no `make` target for this yet.
