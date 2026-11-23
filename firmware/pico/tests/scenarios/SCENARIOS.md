# Scenario specs (draft for review)

Each scenario is a synthetic stream (labeled `SYNTH`) fed to the detector core
at the 100 ms window rate, with expected outcomes. They are written here first
for review; after approval they become C files in this directory, mapped to
`US-n` in `../TRACE.md`, and must **fail** until `detect` exists.

Common setup: sample at 10 ms blocks; noise floor ≈ 0.69 V (RF_BOARD.md) with
~2 LSB (12-bit) Gaussian noise; gyro bias calibrated in the first 1 s; seeds
fixed so every run is reproducible. "Level" is dBm at the detector input via
`P = V/0.0309 - 74.7`. Times are from stream start. Units: window = 100 ms.

Legend: **A** = reaches ALERT, **¬A** = never reaches ALERT, **D** = DEGRADED.

## US-1 Warn on approach
| ID | Stream | Expect |
|---|---|---|
| S1.1 | Continuous carrier, level ramps -55 -> -15 dBm over 20 s (steady dive), no IMU motion | A; first ALERT <= 3 s after level exceeds floor+margin |
| S1.2 | Dive from 800 m at 40 m/s and 20 m/s, 500 mW; level `= P0 - 20·log10(d/800)` | A in both; warning time = (range at ALERT)/v >= 16 s for the 40 m/s case when the signal is detectable at 800 m |
| S1.3 | Same dive at 25 mW and 200 mW | A, later in range; reports the equivalent range at ALERT (information, not pass/fail) |
| S1.4 | Dive with 2 dB Gaussian fading (multipath) | A, within 1 s of the S1.2 time |
| S1.5 | Signal arrives only in the back sector | A (non-directional alert); same for front only |
| S1.6 | Signal never rises above floor + margin | ¬A (sensitivity limit is respected, no hallucinated alert) |

## US-2 No false alarms from Wi-Fi
| ID | Stream | Expect |
|---|---|---|
| S2.1 | Wi-Fi bursts, 5/20/50/90% duty, packet lengths 0.2-5 ms, random gaps, at -45 dBm, 1 h simulated each | ¬A |
| S2.2 | Same at saturation level (-10 dBm) | ¬A at 5/20/50% duty; 90% duty is a **known-limit case**: result recorded, not asserted (Q1) |
| S2.3 | Beacon-only (100 ms period, 0.3 ms bursts) | ¬A, and does not move the baseline noticeably |
| S2.4 | Wi-Fi bursts that slowly rise 20 dB over 20 s (walking toward a router) | ¬A (rising but bursty: duty below threshold) |
| S2.5 | Stationary strong continuous carrier at -30 dBm for 10 min (camera/PtP link) | no ALERT after the initial settle; documented per Q1/Q4 [needs answer] |
| S2.6 | Wi-Fi bursts overlapping a weak rising continuous carrier | A once carrier + bursts cross the confirm criteria (hardest case, expected to need tuning) |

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
| S4.1 | Wearer turning; loud continuous signal (-30 dBm) appears mid-turn on one sector, not tracking yaw | A (delay <= confirm window + 1 s) |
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
| R1 | Floor drifts +/-5 dB over 30 min (temperature) | baseline follows; no ALERT; S1.1 still A at the end of drift |
| R2 | Sector gain mismatch up to 6 dB | S3.* still ¬A; S1.* still A |
| R3 | Narrow (1-3 window) dropouts inside a continuous dive | still A |
| R4 | ADC DC offset +/- 20 LSB | no ALERT from offset alone |
| R5 | Timestamp jumps backward / u32 wrap | no crash; windows near the jump invalid |
| R6 | Random garbage (fuzz-style) streams | never crash; outputs in range (also fuzz test) |
