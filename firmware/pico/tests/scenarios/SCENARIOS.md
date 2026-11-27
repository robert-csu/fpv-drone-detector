# Scenario specs

Updated 2026-11-26, after Sprint 13. Each scenario is a synthetic stream (labeled `SYNTH`) fed to
the detector core at the 100 ms window rate, with expected outcomes. They are
written here first; when a sprint starts, its rows become C files named
`scenario_*.c` in this directory, mapped to `US-n` in `../TRACE.md` (not yet
written).

Common setup: sample at 10 ms blocks; noise floor ≈ 0.69 V (RF_BOARD.md) with
~2 LSB (12-bit) noise; gyro bias calibrated in the first 1 s; seeds fixed so
every run is reproducible. "Level" is dBm at the detector input via
`P = V/0.0309 - 74.7`. Sources and the floor combine by adding powers
(`../power.h`, Sprint 4b). Times are from stream start. Units: window = 100 ms.

Legend: **A** = reaches ALERT, **¬A** = never reaches ALERT, **D** = DEGRADED.

## Status (what exists as running tests)

| File | Covers |
|---|---|
| `scenario_strong_signal.c` | S4.1 without IMU: constant -30 dBm for 5 s, first ALERT at window 30 (3.0 s) |
| `scenario_noise_floor.c` | S1.6: idle floor for 60 s never leaves IDLE |
| `scenario_adc_offset.c` | R4: floor ± 20 counts for 60 s never leaves IDLE |
| `scenario_signal_appears.c` | extra: 2 s of floor, then a loud signal; first ALERT at window 50, so the confirm window starts when the signal does |
| `scenario_dive.c` | S1.2, S1.3 (as ±10 dB cases, not literal mW), S1.4, S1.5, far-below-floor variant of S1.6; prints the warning times |
| `tests/unit/test_detect_trend.c` | S1.1 in part: a +2 counts/window ramp, not the full -55 to -15 dBm over 20 s |
| `tests/unit/test_detect_meta.c`, `test_detect_constant.c` | metamorphic and exhaustive properties of the Sprint 1 and 2 rules; the meta test also covers gaps and ties |
| `scenario_wifi.c` | S2.1, S2.2, S2.3, S2.4, S2.6, S2.7, S2.8 at the sample level, each with a no-gate control; 5 simulated minutes per case |
| `scenario_wifi_sweep.c` | a 100-case random false-alarm sweep through the gate |
| `tests/unit/test_detect_gate.c`, `test_detect_gate_property.c` | the gate, including an exhaustive check over all 4096 levels |
| `scenario_drift.c` | R1 and R2: ±5 dB drift over 30 min and 6 dB board mismatch, compared with no drift |
| `scenario_soak.c` | 48 simulated hours with drift, bursts, empty windows, a wrapping timestamp and hourly dives |
| `scenario_power_on.c` | powering on next to a strong source, and a drone rising over a moderate one |
| `tests/unit/test_power.c` | the test helper that adds signal powers |
| `tests/unit/test_histogram.c`, `test_detect_quiet.c` | the histogram percentile and the quiet level in the detector |
| `scenario_quiet.c` | US-1: a dive with 30% and 50% Wi-Fi keeps the no-Wi-Fi warning |
| `tests/unit/test_detect_rising_gap.c` | the two gate limits |
| `scenario_digital.c` | D5: digital dives at 60 to 90% duty, and a busy router standing and walking |
| `tests/unit/test_detect_evidence.c` | the confirm count: hits, misses, limits and a reference model |
| `scenario_dropouts.c` | R3 in part: a dive with one window failing the gate now and then |
| `tests/unit/test_wobble.c`, `test_detector_wobble.c` | the learned wobble margin and its use in the detector |
| `scenario_wobble.c` | US-2: an hour of slow 0.5-2 dB wobble; dives after wobble and next to a swinging source |
| `tests/unit/test_baseline.c`, `test_detect_baseline.c`, `test_duty_threshold.c`, `test_detect_offset.c` | the baseline tracker, its use in the detector, the duty threshold, and the level-offset property |

| `tests/unit/test_alert.c`, `test_pattern.c`, `test_detect_report.c` | tiers, beep and buzz patterns, and the level and rise rate the detector reports |
| `scenario_tiers.c` | US-6, US-13: camera at power-on; a dive through the tiers, then hovering |
| `tests/unit/test_health.c`, `test_detect_health.c` | US-5: dead, railed and flat sectors |
| `tests/unit/test_imu_yaw.c`, `test_imu_motion.c` | turning rate, calibration, turn edges |
| `scenario_imu_hard.c` | walking, sprinting, drop, vibration, jumps, tilting, motor running |
| `scenario_motion_rf.c` | what the detector does without fusion while the wearer moves |
| `tests/unit/test_fusion.c`, `scenario_fusion.c`, `scenario_fusion_hard.c` | US-3, US-4: turn and walking rules, and attempts to make motion hide a drone |
| `tests/unit/test_imu_health.c`, `test_detect_confirm.c`, `scenario_imu_failure.c` | US-8 |
| `tests/unit/test_window.c`, `test_window_builder.c`, `test_blocks.c`, `test_record.c`, `tests/replay_skeleton_test.sh` | samples to windows, lost blocks, the record format and replay |
| `tests/unit/test_logfmt.c`, `test_soak.c` | the flash log format, what gets kept, USB commands |
| `tests/unit/test_detect_report_quiet.c`, `test_imu_edges.c`, `test_requirements.c` | gaps found by mutation testing |
| `tests/unit/test_app.c`, `test_monitor.c` | the firmware's own decisions with the hardware replaced, and the sign-of-life line |

Rows below not marked as built are not covered by a test.


## US-1 Warn on approach
| ID | Stream | Expect |
|---|---|---|
| S1.1 | Continuous carrier, level ramps -55 -> -15 dBm over 20 s (steady dive), no IMU motion | A; first ALERT <= 3 s after the trend rule qualifies. **Partly covered** (see Status). |
| S1.2 | Dive from 3000 m at 40, 30 and 20 m/s, 500 mW (-52 dBm at 800 m); level `= P800 - 20·log10(d/800)`, added to the floor | A. **Simulated (Sprint 4f): 19.5 s, 22.9 s, 29.6 s of warning** at 40, 30, 20 m/s. Guards: see the test. The 16 s design target is exceeded in simulation only; not verified. |
| S1.3 | Same dive 10 dB stronger and 10 dB weaker | A. **Simulated (Sprint 4f): 36.2 s and 7.4 s.** Information about range, not a pass/fail on the target. |
| S1.4 | Dive with 2 dB uniform fading (multipath) | A. **Simulated (Sprint 4f): 20.0 s** (versus 19.5 s without fading). |
| S1.5 | Signal arrives only in the back sector, then only in the front | A (non-directional alert). **Simulated (Sprint 4f): 19.6 s back only, 19.5 s front only.** |
| S1.6 | Signal never rises above floor + margin | ¬A (sensitivity limit is respected, no hallucinated alert) |

## US-2 No false alarms from Wi-Fi
Decision 2026-11-24: the duty gate applies to both the trend rule and the absolute-level rule.

| ID | Stream | Expect |
|---|---|---|
| S2.1 | Wi-Fi bursts, 5/20/50/90% duty, packet lengths 0.2-5 ms, random gaps, at -45 dBm, 5 simulated minutes each | ¬A. **Built, passes** (and the no-gate control also stays quiet: the level is too low to matter) |
| S2.2 | Same at saturation level (-10 dBm) | ¬A at 5/20/50% duty; **90% duty is also stopped by the gate** (the control alerts). **Built.** The real limit is above 95% duty: a recorded 97% case alerts through the gate. |
| S2.3 | Beacon-only (100 ms period, 0.3 ms bursts) | ¬A. **Built.** "Does not move the baseline" belongs to Sprint 4a. |
| S2.4 | Wi-Fi bursts that slowly rise 20 dB over 20 s (walking toward a router) | ¬A (rising but bursty: duty below the gate). **Built; the no-gate control alerts**, so the gate is what stops it. |
| S2.5 | *Moved to US-13 (S13.1).* A static strong continuous source is now a learning scenario. | |
| S2.6 | Wi-Fi bursts overlapping a weak rising continuous carrier | A. **Built, passes. Sprint 4c: a 500 mW dive (from 1500 m) over 50% duty Wi-Fi at -45 dBm alerts at about 564 m, 14.1 s of warning** (8.8 s on the mean level alone). `scenario_quiet.c` covers the dive from 3000 m. Guard >= 7 s. |
| S2.7 | **Step to a moderate continuous level** (floor, then a constant -46 dBm): a source switching on | **Known behavior, built and asserted (alerts within 5 s of the step); unchanged by Sprint 3:** alerts about 3 s after the step (window 90 for a step at window 61), then clears once the step leaves the 5 s history. Continuous, so the duty gate does not change it; it is indistinguishable from a drone appearing. Recorded, not "fixed". |
| S2.8 | A loud (-10 dBm) **bursty** source at 60% duty: a router next to the wearer. Block means average bursts with gaps, so the window level is about -27 dBm, above the alert level (at 50% it is -31 dBm, just below); without the gate the absolute rule fires. (At 20% duty the mean is about -44 dBm and nothing fires with or without the gate, so that case proves nothing.) | ¬A (this is what gating the absolute-level rule buys) |

## US-3 Turning/walking is not a threat
| ID | Stream | Expect |
|---|---|---|
| S3.1 | Fixed source; wearer turns (front/back swap) | at most tier 1. **Built** (`scenario_fusion.c`): 0 s of beeping; a gentle buzz remains. |
| S3.2 | Same, turn at 3 speeds (45, 120, 300 deg/s) | at most tier 1. Not built as separate speeds. |
| S3.3 | Fixed bursty Wi-Fi; wearer walks (2 Hz step energy, +-3 dB RF jitter at step cadence) | no beeping. Not built: step-rhythm jitter is not discounted. |
| S3.4 | Wearer running (3 Hz, +-6 dB jitter) | no beeping. Not built with RF jitter; the IMU side is (`scenario_imu_hard.c`). |
| S3.5 | Crouch/stand or drop with a fixed source | no beeping. **Partly built** (`scenario_motion_rf.c`: drop and ducking behind cover stay silent). |

## US-4 Must-pass: drone appears during motion
| ID | Stream | Expect |
|---|---|---|
| S4.1 | Wearer turning; a drone appears | alerts, never silenced. **Built** (`scenario_fusion.c`, `scenario_fusion_hard.c`): dive just after a turn beeps 13.2 s out. |
| S4.2 | Wearer walking; dive starts mid-walk | alerts. **Built:** gentle buzz from about 19 s, beep 5.4 s out. |
| S4.3 | Wearer turning with IMU saturated or stuck "turned" | alerts. **Built** (stuck turn flag): beep 19 s out. |
| S4.4 | Signal appears when the IMU is frozen or failed | alerts. **Built** (`scenario_imu_failure.c`): about 16 s out. |

## US-5 Faults
| ID | Stream | Expect |
|---|---|---|
| S5.1 | Front sector stuck at code 0 | front DEGRADED after 5 windows; a dive on the back still alerts. **Built.** |
| S5.2 | Front sector railed at 4095 | DEGRADED; does not ALERT. **Built.** |
| S5.3 | Front flat (no noise) for 5 windows | DEGRADED. **Built**; the spread limit is unverified on hardware. |
| S5.4 | Degraded sector returns to normal | recovers after 2 s, reported. **Built.** |
| S5.5 | Both sectors DEGRADED | state DEGRADED, fault chirp, no ALERT. **Built** (state); the chirp wiring is in `main.c` and untested. |
| S5.6 | Sector fails during an active ALERT | clears if the other sector holds no evidence. **Built.** |

## US-6 Alert behavior
| ID | Stream | Expect |
|---|---|---|
| S6.1 | Rising signal | tier rises with the rise rate. **Built** (`scenario_tiers.c`). |
| S6.2 | Signal ends | steps down only after 3 s. **Built** (`test_alert.c`). |
| S6.3 | Signal flickers off for 1 s mid-dive | no chatter. **Partly built** (one missed window changes nothing). |
| S6.4 | Fault event | fault pattern, not a threat pattern. **Built** (`test_pattern.c`). |
| S6.5 | Strong steady source | tier 1 for 10 s, then silent; a risen then steady one 30 s. **Built.** |

## US-13 Static sources get a short buzz
Decision 2026-11-25 (learning sources away was replaced and never built).

| ID | Stream | Expect |
|---|---|---|
| S13.1 | Strong source from power-on | 10 s gentle buzz, then silent. **Built** (`scenario_tiers.c`): 9.9 s of 10 minutes. |
| S13.2 | A drone dive on top of a silenced source | wakes once 3 dB stronger. **Built** at unit level (`test_alert.c`); no end-to-end scenario. |
| S13.3 | Drone much weaker than the static source | masked until the total rises; known limit. |
| S13.4 | A dive that stops and hovers | buzz about 30 s, then silent. **Built:** 36 s. |
| S13.5 | Camera switching on mid-session | beeps briefly, then buzzes 30 s. Known false alarm, not in a repo test. |
| S13.6 | Walking toward a camera | tier 1 only. **Built** (`scenario_fusion.c`): 0.7 s of beeping. |

## US-7 No silent loss
| ID | Stream | Expect |
|---|---|---|
| S7.1 | 60 s at full rate, consumer keeps up | lost blocks 0. Sprint 15 (hardware). |
| S7.2 | Consumer stalls 400 ms | ring absorbs it: drops 0 |
| S7.3 | Consumer stalls | lost blocks counted exactly, window unusable. **Partly built** (`test_blocks.c`, `test_window_builder.c`). |
| S7.4 | seq counter wraps u32 | no false gap |

## US-8 IMU failure
| ID | Stream | Expect |
|---|---|---|
| S8.1 | 3 bad reads then recovery within 2 s | reset, no state change. **Built.** |
| S8.2 | IMU gone > 5 s | fusion off, confirm window 6 s, dive still alerts. **Built:** about 16 s out. |
| S8.3 | No IMU at boot | radio only, no hang. **Built** in simulation; the no-hang claim needs Sprint 15. |
| S8.4 | Frozen or garbage values | frozen: treated as failed (**built**). Random garbage: not recognized; it can only lower alerts to tier 1. |

## US-9/10/11/12 Infrastructure
| ID | Stream | Expect |
|---|---|---|
| S9.1 | Worst-case block (all samples above threshold, max gaps) | features finish < 5 ms on the host cycle model |
| S10.1 | Any scenario stream -> log -> replay | identical decisions. **Partly built:** one window round-trips through the log as the same record. |
| S10.2 | Log with corrupted record / truncated tail | damaged entries are skipped and reported. **Built** at unit level (`test_logfmt.c`). |
| S11.1 | Change a threshold constant only in the config header | one-file edit changes behavior; nothing else needs to change |
| S12.1 | Sign-of-life stream: dead board / railed / normal | prints the right diagnosis. **Built** (`test_monitor.c`, `test_app.c`). |

## Robustness extras (supporting US-1..US-5, from the adversarial list)
| ID | Stream | Expect |
|---|---|---|
| R1 | Floor drifts +/-5 dB over 30 min (temperature) | baseline follows; no ALERT; S1.1 still A at the end of drift. **Built** (`scenario_drift.c`): 19.6 s and 19.2 s against 19.5 s, no false WATCH. A floor-only rise of 5 dB gives 12.5 s (recorded limit). |
| R2 | Sector gain mismatch up to 6 dB | S3.* still ¬A; S1.* still A. **Built for the dive** (`scenario_drift.c`): 19.3, 18.9 and 19.4 s against 19.6 s for one matched sector. The turning cases (S3) are not built yet. |
| R3 | Narrow (1-3 window) dropouts inside a continuous dive | still A. **Partly built** (`scenario_dropouts.c`, Sprint 4f): single windows that fail the gate; every 2 s still gives 19.3 s, one in 4 is missed. Level drops to the floor and 2-3 window dropouts are not tested. |
| R4 | ADC DC offset +/- 20 LSB | no ALERT from offset alone. **Built** (`scenario_adc_offset.c`). |
| R5 | Timestamp jumps backward / u32 wrap | no crash; windows near the jump invalid |
| R6 | Random garbage (fuzz-style) streams | never crash; outputs in range. **Done in Sprint 13** by a fuzz campaign that is not part of the repository; `test_detect_random.c` and `test_features_random.c` remain. |
