# Scenario specs

Updated 2026-11-25. Each scenario is a synthetic stream (labeled `SYNTH`) fed to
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

Everything else below is not built yet.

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
| S3.1 | Fixed continuous -40 dBm source behind; wearer turns 180° over 2 s (front/back swap tracks gyro) | ¬A |
| S3.2 | Same, turn at 3 speeds (45, 120, 300 °/s) | ¬A each |
| S3.3 | Fixed bursty Wi-Fi; wearer walks (2 Hz step energy, ±3 dB RF jitter at step cadence) | ¬A |
| S3.4 | Wearer running (3 Hz, ±6 dB jitter) | ¬A |
| S3.5 | Crouch/stand (single large accel excursion) with fixed source | ¬A |

## US-4 Must-pass: drone appears during motion
| ID | Stream | Expect |
|---|---|---|
| S4.1 | Wearer turning; loud continuous signal (-30 dBm) appears mid-turn on one sector, not tracking yaw | A (delay <= confirm window + 1 s). **Built without the IMU** as `scenario_strong_signal.c` / `scenario_signal_appears.c`. Note: under US-13 the signal must be *novel* (rise above the baseline); a loud signal present from the first window becomes a learning case. |
| S4.2 | Wearer walking; dive signal starts mid-walk | A |
| S4.3 | Wearer turning with IMU saturated (±full-scale gyro) | A; IMU saturation never blocks an alert |
| S4.4 | Signal appears when IMU is frozen/failed | A (see US-8) |

## US-5 Faults
| ID | Stream | Expect |
|---|---|---|
| S5.1 | Front sector stuck at code 0 | front D after 5 windows; back keeps working: dive on back -> A |
| S5.2 | Front sector railed at 4095 | D; does not ALERT (railed ≠ drone) |
| S5.3 | Front flat at idle level (variance < 2 LSB) for 5 windows | D |
| S5.4 | D sector returns to normal | recovers; "recovered" event |
| S5.5 | Both sectors D | fault chirp; no ALERT is possible (no usable RF), device reports "no RF" |
| S5.6 | Sector fails during an active ALERT | ALERT continues if the other sector holds the evidence; otherwise clears after hysteresis |

## US-6 Alert behavior
| ID | Stream | Expect |
|---|---|---|
| S6.1 | Rising signal | beep period and haptic duty monotonic non-decreasing in confidence |
| S6.2 | Signal ends | ALERT clears only after >= 3 s of quiet (not on a 1-window dropout) |
| S6.3 | Signal flickers off for 1 s mid-dive | no ALERT chatter: <= 1 ALERT onset |
| S6.4 | Fault event | fault pattern, not threat pattern |
| S6.5 | ALERT with the `learning` flag set | learning pattern (occasional chirp, no haptic), distinct from the threat and fault patterns |

## US-13 Static sources are learned away
Decision 2026-11-24. Thresholds `LEARN_MINUTES`, `BASELINE_BAND_DB`, `BASELINE_MARGIN_DB`, `LATCH_MINUTES` are placeholders. Streams run in simulated time (minutes of windows, no real waiting).

| ID | Stream | Expect |
|---|---|---|
| S13.1 | Strong continuous source (-30 dBm) present from power-on, wearer still, for `LEARN_MINUTES` + 10 min | ALERT with `learning` set from about 3 s (quiet pattern); after `LEARN_MINUTES` within the band: IDLE, silent for the remaining 10 min |
| S13.2 | S13.1, then a drone dive begins on top of the learned source | A with `learning` clear (full alert) once the total is `BASELINE_MARGIN_DB` above the baseline |
| S13.3 | Drone 10 dB weaker than the static source, diving | masked until the total rises by the margin; **range at ALERT reported, not asserted** (energy detector adds powers; known limit) |
| S13.4 | A dive causes a full alert, then the signal plateaus at a constant level for `LEARN_MINUTES` | **not learned** during `LATCH_MINUTES`: the baseline is unchanged |
| S13.5 | Level wanders inside the band for `LEARN_MINUTES`, then steps up by 8 dB | A (novel: a rise above the baseline) |
| S13.6 | A rise ends in a plateau shortly after WATCH or ALERT | learning does not start until `LEARN_MINUTES` after the last WATCH or ALERT |
| S13.7 | Wearer walks toward a learned camera (about 0.6 dB/s rise) | A. **Known false alarm**; the IMU may lower confidence only (US-4) |
| S13.8 | A camera is switched on near the wearer mid-session: step to a moderate continuous level | A (same as S2.7, indistinguishable from a drone appearing); not learned during the latch |

## US-7 No silent loss
| ID | Stream | Expect |
|---|---|---|
| S7.1 | 60 s at full rate, consumer keeps up | drops 0, gaps 0 |
| S7.2 | Consumer stalls 400 ms | ring absorbs it: drops 0 |
| S7.3 | Consumer stalls 3 s (ring overflows) | drops counted exactly, seq break visible, affected windows invalid, none counted toward the confirm window |
| S7.4 | seq counter wraps u32 | no false gap |

## US-8 IMU failure
| ID | Stream | Expect |
|---|---|---|
| S8.1 | 3 consecutive NACKs then recovers within 2 s | reset logged, fusion resumes, no state change |
| S8.2 | IMU gone > 5 s | fusion off; confirm window = 6 s; S3.* scenarios *may* false-alarm here (documented cost); S1.* and S4.4 still A |
| S8.3 | No IMU at boot | starts in RF-only mode, no hang |
| S8.4 | IMU returns frozen/garbage values | detected as fault, treated as S8.2 |

## US-9/10/11/12 Infrastructure
| ID | Stream | Expect |
|---|---|---|
| S9.1 | Worst-case block (all samples above threshold, max gaps) | features finish < 5 ms on the host cycle model |
| S10.1 | Any scenario stream -> log -> replay | identical decisions; byte-identical re-log |
| S10.2 | Log with corrupted record / truncated tail | read stops at last good record, count reported |
| S11.1 | Change a threshold constant only in the config header | one-file edit changes behavior; nothing else needs to change |
| S12.1 | Sign-of-life stream: dead board / railed / normal | prints the right diagnosis |

## Robustness extras (supporting US-1..US-5, from the adversarial list)
| ID | Stream | Expect |
|---|---|---|
| R1 | Floor drifts +/-5 dB over 30 min (temperature) | baseline follows; no ALERT; S1.1 still A at the end of drift. **Built** (`scenario_drift.c`): 19.6 s and 19.2 s against 19.5 s, no false WATCH. A floor-only rise of 5 dB gives 12.5 s (recorded limit). |
| R2 | Sector gain mismatch up to 6 dB | S3.* still ¬A; S1.* still A. **Built for the dive** (`scenario_drift.c`): 19.3, 18.9 and 19.4 s against 19.6 s for one matched sector. The turning cases (S3) are not built yet. |
| R3 | Narrow (1-3 window) dropouts inside a continuous dive | still A. **Partly built** (`scenario_dropouts.c`, Sprint 4f): single windows that fail the gate; every 2 s still gives 19.3 s, one in 4 is missed. Level drops to the floor and 2-3 window dropouts are not tested. |
| R4 | ADC DC offset +/- 20 LSB | no ALERT from offset alone. **Built** (`scenario_adc_offset.c`). |
| R5 | Timestamp jumps backward / u32 wrap | no crash; windows near the jump invalid |
| R6 | Random garbage (fuzz-style) streams | never crash; outputs in range. **Partly built** (`test_detect_random.c`, `test_features_random.c`). |
