# Pico W firmware: sprint plan

DRAFT for review. Each sprint delivers **one working behavior** end to end
(stream in -> decision out on the host), not a set of files. Code appears
only as the minimum needed to make that sprint's tests pass; modules
(`ring`, `features`, ...) grow sprint by sprint and are never written ahead
of the behavior that needs them. Stories: `USER_STORIES.md`. Scenario
IDs (S1.1, R1, ...): `tests/scenarios/SCENARIOS.md`.

## Rules every sprint follows (TDD loop and Definition of Done)

**Loop, per behavior inside a sprint:**
1. **Red.** Write the sprint's tests first: unit tests for each new function
   (normal, boundary, error), plus the scenario(s) for the behavior. Run them;
   they must fail *for the right reason* (assertion, not a compile error
   or a missing file). Commit the red tests.
2. **Green.** Write the least code that passes. No behavior without a failing
   test that demanded it.
3. **Refactor.** Clean up with the suite green. Constants go to `config.h`
   (US-11) from the first sprint, never as magic numbers.
4. **Harden.** Add property / metamorphic / boundary tests that try to break
   what was just built.

**Definition of Done (all required to close a sprint):**
- all tests from every earlier sprint still pass (regression, `tools/run_all_tests.sh`)
- built with `-Wall -Wextra -Werror -Wconversion -Wshadow`, ASan + UBSan clean
- line coverage of this sprint's code 100%, branches >= 90% (gaps justified in `tests/TRACE.md`)
- `tests/TRACE.md` updated: each story touched maps to scenarios and unit tests
- no `malloc`, no globals in `core/` (grep check)
- demo: one command prints the sprint's scenarios with PASS/FAIL
- you have reviewed any scenario whose expected value I had to guess

Test-first applies to scenarios too: when a sprint begins, I turn its rows
from `SCENARIOS.md` into runnable C and they go red before any implementation.

---

## Sprint 0: Walking skeleton (no behavior yet)
**Goal:** the build, the test runner, and an end-to-end pipe that always says
IDLE. Everything later plugs into it.
**Stories:** infrastructure only.
**TDD**
- Red: harness self-test (a deliberately failing assert is reported as failure, exit code non-zero; a passing one is silent); `detect_step()` called with an empty window returns state IDLE and does not crash; `replay` on an empty stream prints nothing and exits 0.
- Green: `CMakeLists.txt` (host + `pico_w`), the ~30-line assert harness, stub `detect_step` returning IDLE, `tools/run_all_tests.sh`.
- Harden: the script fails if any warning appears; blink `pico_w` target links (proves SDK installed).
**Done when:** `run_all_tests.sh` is green, and a deliberately broken test turns it red.

## Sprint 1: See a strong continuous signal (absolute level) -> ALERT
**Goal:** the simplest useful detector: a loud, continuous signal held for the confirm window produces ALERT. Covers the "drone is already close" case (Q4).
**Stories:** US-4 (absolute-level part), US-11 (config introduced), US-1 partial.
**Scenarios:** S1.6, S4.1 (without IMU), R4.
**TDD**
- Red (unit): `adc_to_dbm()` hits datasheet points (0.69 V -> ~floor, 1.80 V -> ~-16 dBm) within 0.1 dB; saturates at 0 and 4095 without overflow; `block_stats()` returns exact mean/max/count above threshold on constant, ramp and square-wave blocks, on 1-sample and max-size blocks; `window_aggregate()` of 10 blocks equals the mean of block means; confirm counter needs N consecutive qualifying windows and resets on one miss.
- Red (scenario): constant -30 dBm for 5 s -> ALERT at confirm time (3 s +- 1 window); constant at floor -> never; ADC DC offset +-20 LSB -> never.
- Green: `calib`, `features` (block + window), the minimal `detect` (threshold + confirm), `config.h`.
- Harden: property test, output dBm monotonic in ADC counts; differential test vs a `double` reference over random blocks (error <= 0.1 dB).
**Done when:** the three scenarios pass and the property/differential tests run 10^5 random cases clean.

## Sprint 2: Detect an approach (rising power trend)
**Goal:** alert earlier than Sprint 1 by recognizing a steady rise, for a dive that starts at the sensitivity limit.
**Stories:** US-1.
**Scenarios:** S1.1-S1.5, S1.2/S1.3 warning-time numbers.
**TDD**
- Red (unit): `ls_slope()` exact on a synthetic ramp, zero on constant, correct sign, correct with a not-yet-full window (returns "not ready"); fixed-point slope vs float reference within 5%; slope uses only valid windows.
- Red (scenario): the dive profiles with `-20 log10(d/800)`, 20 and 40 m/s, 25/200/500 mW; warning time reported; S1.4 fading; single-sector arrivals.
- Green: slope over a 5-10 s history buffer, trend rule added to `detect`.
- Harden: metamorphic: time-shifted stream gives identical decisions; both sectors scaled by the same small gain error give the same decision; a slope-only rule never alerts on constant input.
**Done when:** the 40 m/s case reports >= 16 s of warning in the simulation, and results for the other powers are recorded in TRACE.md.

## Sprint 3: Reject Wi-Fi (continuity / duty cycle)
**Goal:** bursty traffic does not alert, continuous video does.
**Stories:** US-2.
**Scenarios:** S2.1-S2.6.
**TDD**
- Red (unit): `duty_cycle()` exact on known waveforms (0, 5, 50, 100%), threshold boundary exactly at the limit, handles blocks with no gaps/all gaps.
- Red (scenario): Wi-Fi 5/20/50/90% at -45 and -10 dBm for 1 h simulated each -> no ALERT (90% at saturation recorded, not asserted, per Q1); beacon-only; rising bursty; stationary carrier (needs your answer to Q1/Q4); bursts overlapping a weak carrier (expected to fail at first, drives tuning).
- Green: duty feature plus rule "ALERT needs duty >= threshold AND (trend OR absolute level)".
- Harden: property test, a stream with duty below threshold never alerts regardless of level below the absolute cap; false-alarm rate sweep over random burst parameters; coverage of the Q1 decision.
**Done when:** the whole S2 table passes; S2.6 either passes or is recorded as a known limit with the measured SNR needed.

## Sprint 4: Follow the noise floor (baseline tracking)
**Goal:** temperature and slow drift don't cause alerts or hide real signals.
**Stories:** US-1, US-2 robustness.
**Scenarios:** R1, R2, S2.3 (beacons must not pull the baseline).
**TDD**
- Red (unit): baseline tracker converges to a constant floor within T; ignores short excursions; does not follow a sustained rising signal (it must not "learn" the drone); handles initial warm-up; per-sector independence.
- Red (scenario): floor drifting +-5 dB over 30 min then a dive -> ALERT time within 1 s of the no-drift case; 6 dB sector mismatch.
- Green: slow asymmetric-IIR (or min-tracker) baseline; margins become relative to the baseline.
- Harden: soak 48 h simulated: baseline never overflows or wedges; metamorphic test: adding a constant dB offset to a sector plus the same offset to its baseline gives identical decisions.
**Done when:** R1 and R2 pass and all earlier scenarios still pass with baseline tracking switched on.

## Sprint 5: Alert lifecycle and confidence (hysteresis, chatter, patterns)
**Goal:** ALERT behaves sanely over time: no chatter, clears only after real silence, produces a confidence value that drives beeper/haptic.
**Stories:** US-6.
**Scenarios:** S6.1-S6.4.
**TDD**
- Red (model-based): a table of (state, event) -> next state for IDLE / WATCH / ALERT checked exhaustively; confirm and hysteresis timers at their exact edges (N-1, N, N+1 windows).
- Red (unit): `confidence()` is monotonic non-decreasing in level and slope and bounded [0,1]; `alert_pattern()` maps confidence to beep period and haptic duty within configured ranges and returns a distinct pattern for threat vs fault.
- Red (scenario): signal flickers off 1 s -> one ALERT onset only; signal gone -> clears after >= 3 s.
- Green: the state machine hardened into an explicit transition table; pure `alert_pattern()` (no PWM yet).
- Harden: property: ALERT is never entered without a full confirm window; no state sequence outside the legal edges over random streams.
**Done when:** the exhaustive transition test passes and the property test finds no illegal edge in 10^6 steps.

## Sprint 6: Sector faults (DEGRADED)
**Goal:** a dead/stuck/railed sector is detected, isolated, and reported as a fault, not a threat.
**Stories:** US-5.
**Scenarios:** S5.1-S5.6, R5 (backward timestamps).
**TDD**
- Red (unit): `sector_health()` classifies stuck-at-0, railed, flat (variance < 2 LSB for 5 windows), and normal; boundary at exactly 5 windows and exactly 2 LSB; recovery after M normal windows.
- Red (scenario): front stuck, back dive -> ALERT from back alone; railed front never alerts; both degraded -> fault, no ALERT; sector fails mid-ALERT.
- Green: health tracking per sector; degraded sectors excluded from the decision; fault event out of `detect`.
- Harden: property: a DEGRADED sector never contributes to ALERT; fault-injection doubles (ADC stuck then returns, noise-only, sudden step).
**Done when:** S5 table passes, the injected faults never crash, and recovery events appear.

## Sprint 7: IMU features (turn and step measurement)
**Goal:** reliable wearer-motion measurements, nothing fused yet.
**Stories:** US-3 (measurement half).
**TDD**
- Red (unit): gyro bias calibration from a still window (and rejects the window if it isn't still); `gyro_rate()` removes bias, handles +-full-scale; `yaw_integrate()` matches a known turn within 2%; `step_energy()` detects 2 Hz walking and 3 Hz running from synthetic accel, ignores a single bump; accel/gyro scale factors match the MPU-6050 datasheet (16384 LSB/g at +-2g; configured +-8g/+-1000 dps scales per TESTING.md Phase 3).
- Green: `imu_feat` only. Grabs the validated bias and thresholds from `pipeline_demo.py`.
- Harden: property: outputs finite and bounded for any int16 input; metamorphic: negating all gyro axes negates yaw and leaves rate magnitude unchanged.
**Done when:** unit tests pass; no scenario changes (detector unchanged).

## Sprint 8: Fusion: turning and walking don't alert, drones during motion still do
**Goal:** the core safety behavior: reject self-induced RF changes without ever vetoing a real threat.
**Stories:** US-3, US-4.
**Scenarios:** S3.1-S3.5, S4.1-S4.4, R2 with motion.
**TDD**
- Red (unit): `swap_consistency()` high when front/back power change tracks yaw, low when it doesn't; `jitter_discount()` removes step-correlated variance but leaves a trend; confidence reduction is bounded and never reaches the absolute-level threshold.
- Red (scenario): every S3 and S4 row. S4 rows are written first and gate the sprint.
- Green: fusion rules (a) turn-tracking, (b) step discount, (c) IMU lowers confidence only.
- Harden: property: for any IMU input (including garbage), a signal above the absolute level for the confirm window **always** alerts (the veto-proof invariant); metamorphic: mirroring front/back together with yaw sign mirrors decisions; sweep turn speeds 10-500 deg/s.
**Done when:** the veto-proof property holds over 10^6 random IMU streams and S3/S4 all pass.

## Sprint 9: IMU failure mode
**Goal:** the IMU going away degrades the device gracefully.
**Stories:** US-8.
**Scenarios:** S8.1-S8.4.
**TDD**
- Red (unit): failure counter trips at exactly 3 consecutive errors, resets on one success; 5 s timer boundary; frozen-value detector (identical readings N times); no-IMU-at-boot path.
- Red (scenario): short dropout (no change), long loss (RF-only, confirm window x2), no IMU at boot, garbage IMU; S1.* and S4.4 still alert in RF-only.
- Green: IMU health state and mode switch in `detect`.
- Harden: fault-injection double for the IMU driver interface: NACK bursts of random length; property: mode transitions are legal and reversible.
**Done when:** S8 table passes and no hang is possible (every loop bounded, proven by a timeout test).

## Sprint 10: No silent data loss (ring buffer)
**Goal:** the capture to analysis hand-off has the no-drop guarantee and accounts for any loss.
**Stories:** US-7.
**Scenarios:** S7.1-S7.4.
**TDD**
- Red (unit): ring is empty/full at the right counts; wraparound at the slot boundary and at u32 counter overflow; full -> newest dropped and drop counter increments by exactly 1; sequence numbers contiguous.
- Red (scenario): 60 s full-rate with a fast consumer -> 0 drops; stall 400 ms -> 0 drops; stall 3 s -> exact drop count and invalid windows excluded from confirm.
- Red (concurrency): producer/consumer pthreads, 10^8 records, random stalls, under ThreadSanitizer -> no race, 0 lost-without-count.
- Green: SPSC ring with C11 acquire/release; window validity flag wired into `detect`.
- Harden: fuzz the producer/consumer interleavings with random stall patterns; check `head - tail <= slots` as an invariant assertion.
**Done when:** TSan is clean and the exact-accounting property holds.

## Sprint 11: Record and replay
**Goal:** any run can be recorded and replayed with identical decisions.
**Stories:** US-10.
**Scenarios:** S10.1, S10.2.
**TDD**
- Red (unit): CRC-16 matches a published test vector; detects every single-bit flip and every truncation of a record; record pack/unpack round-trips every field at min/max values; the parser stops at the first bad CRC and reports bytes ignored.
- Red (scenario): every scenario stream -> log -> replay -> identical decisions, byte-identical re-log; corrupted middle and truncated tail.
- Red (fuzz): the log parser on random and mutated files never crashes (ASan/UBSan).
- Green: `logfmt` + `tools/replay.c`; golden-file mechanism in `tests/golden/`.
- Harden: metamorphic: replaying in chunks of different sizes gives the same output; convert scenario streams into the first golden files.
**Done when:** the replay equivalence test passes for all prior scenarios.

## Sprint 12: Sign-of-life and configuration check
**Goal:** a board bring-up mode and a guarantee that tuning is a one-file change.
**Stories:** US-11, US-12.
**Scenarios:** S11.1, S12.1.
**TDD**
- Red (unit): diagnosis text/state for dead, railed, noise-only, and normal inputs; formatting of dBm values; a test that greps the tree and fails on any threshold literal outside `config.h`.
- Red (scenario): changing one constant changes behavior and nothing else needs editing.
- Green: sign-of-life mode as a pure function from block stats to a diagnosis; config audit script.
- Harden: boundary values of each diagnosis class.
**Done when:** the audit script is part of `run_all_tests.sh`.

## Sprint 13: Robustness gate (host-only, before touching hardware)
**Goal:** prove the core, not just exercise it. No new features.
**TDD / activities (each must pass; failures spawn a red test first)**
- Mutation testing on `core/`: every surviving mutant gets a new test that kills it.
- Fuzz campaign (libFuzzer or AFL++) on `detect_step`, the log parser, and the ring, with sanitizers, for a fixed time budget (e.g. 30 min each) plus a seeded corpus.
- 48 h simulated soak, u32 millisecond wrap, accumulators.
- `clang-tidy`, `cppcheck`, `gcc -fanalyzer` clean.
- WCET model: worst-case input per function; stack usage and static RAM budget (`-fstack-usage`, `size`).
- Full adversarial list from `SCENARIOS.md` robustness section (R1-R6).
**Done when:** zero surviving mutants (or each justified), zero sanitizer/analyzer findings, budgets met.

## Sprint 14: Port to the Pico (drivers, cross-compile only)
**Goal:** the same core running in a Pico SDK build; verified by the host tests as far as possible without the board.
**Stories:** US-6 (actuators), US-9.
**TDD**
- Red: driver interface tests with host doubles: `rf_adc_dma` block-ready callback delivers 2500-sample blocks in order and reports overflow; `imu_i2c` retry/reset logic on a scripted NACK sequence; `alert_pwm` converts `alert_pattern()` into the exact PWM frequency/duty values used in the validated MicroPython (2400 Hz beep, 20 kHz motor); `main` loop wiring test: a scripted stream through the doubles gives the same decisions as `replay`.
- Green: thin drivers copying register values, DMA config (divider 0, ping-pong, chained channels, re-arm before the other completes), and pins from `adc_rate_check.py`, `imu_check.py`, `motion_buzz.py`; two-core `main.c`.
- Harden: `pico_w` build in `run_all_tests.sh`, `size` within RAM/flash budget, no `malloc` and bounded stack on both cores.
**Done when:** the Pico target builds, links, fits, and the host wiring test equals `replay`.

## Sprint 15: On-target verification (needs the Pico, not the RF boards)
**Goal:** everything the host can't see.
**Stories:** US-7, US-8, US-9 on real hardware.
**TDD (hardware-in-the-loop: write the pass criterion first, then run)**
- ADC 500 ksps for 5+ s: 0 late blocks, 0 FIFO overflow (matches the MicroPython result: 499.7 ksps).
- ADC + IMU on both cores with beeper and motor firing: 0 ring drops, 0 seq gaps, 0 I2C errors (never measured together before).
- Cycle counter: compute per block < 5 ms worst case (US-9).
- Fake detector (pot on GPIO26, GPIO27 to GND via 1 k): alert level follows the pot; sign-of-life mode shows it.
- Fault injection: pull SDA/VCC mid-run, boot with no IMU: RF-only, no hang.
- Stream a recorded log in over USB; the Pico's decisions equal host `replay` exactly.
- Reset/power: a hung loop is caught by the watchdog and recovers; brown-out at 3.0 V; flash log prefix is CRC-valid after a power pull.
**Done when:** every criterion above is met or has a recorded deviation.

## Sprint 16: RF bring-up, tuning, field (needs the RF boards)
**Goal:** replace guessed constants with measured ones and validate the claim.
**Stories:** US-1, US-2 on real signals.
**TDD (the measured data becomes the tests)**
- Phase 0 bring-up per `TESTING.md` using sign-of-life mode (US-12).
- Record Phase 1/2 streams; each recording is added to `tests/golden/` with an expected decision before the thresholds are changed.
- Fit `config.h` calibration, margins and duty/slope thresholds by replay and a detection-vs-false-alarm sweep; the golden suite must stay green after each change.
- Self-interference: beeper/motor on during a floor recording.
- Field: equivalence-range runs, Wi-Fi vs VTX, ambient false-alarm hours (US-2's <= 1/h).
**Done when:** the measured detection range and false-alarm rate are recorded in `TESTING.md`, whatever they turn out to be.

---

## Ordering, dependencies, and the cut line
```
S0 -> S1 -> S2 -> S3 -> S4 -> S5 -> S6 -> S7 -> S8 -> S9
                                  \              \
                                   S10 (ring)     S11 -> S12 -> S13 -> S14 -> S15 -> S16
```
- S10 (ring) and S11 (log) only depend on S0 and can swap in earlier or later.
- Hardware gates: S15 needs the Pico; S16 needs the Pico and the RF boards (due Nov 25 from JLCPCB, plus shipping).
- Time left: Dec 10 is 17 days away. S0-S9 are the detector's behavior and are the priority. If time runs short, the cut line is: finish S0-S8 and S14 (so the Pico builds), then S15; push S10-S13 depth (mutation, fuzz, soak) after the first working on-target demo, but keep each sprint's own Definition of Done.
- Each sprint ends with a commit and a short note in `tests/TRACE.md`; nothing moves on while a sprint's tests are red.
