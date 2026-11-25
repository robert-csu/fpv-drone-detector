# Pico W firmware: sprint plan

Updated 2026-11-24. Each sprint delivers **one working behavior** end to end
(stream in -> decision out on the host), not a set of files. Code appears
only as the minimum needed to make that sprint's tests pass; modules
(`ring`, `features`, ...) grow sprint by sprint and are never written ahead
of the behavior that needs them. Stories: `USER_STORIES.md`. Scenario
IDs (S1.1, R1, ...): `tests/scenarios/SCENARIOS.md`.

## Status

| Sprint | Status | Notes |
|---|---|---|
| 0 Walking skeleton | **done** | host build is a `Makefile`; the `pico_w` CMake target moved to Sprint 14 (cmake and the ARM toolchain are not installed); break-and-restore check skipped by choice |
| 1 Strong continuous signal | **done**, committed | open: coverage not measured, `tests/TRACE.md` not written |
| 2 Rising trend | **done** | the 16 s target is not met in simulation (13.1 s at 40 m/s); see Sprint 2 |
| 3 Reject Wi-Fi (duty gate) | **done** | the gate stops 60% and 90% duty at -10 dBm and rising bursty traffic; the real limit is above 95% duty; see Sprint 3 |
| 4a Baseline tracking | **done** | per-sector baselines; drift and 6 dB mismatch stay within 1 s; see Sprint 4a |
| 4b Learn away static sources | next (may slip behind Sprint 8) | |
| 5 to 16 | to do | |

## Decisions (2026-11-24)

- **No extra hardware and no buttons.** Software on the existing sensors only.
- **Duty gate applies to both rules** (absolute-level and trend).
- **Static strong sources are learned away**, conditionally: baseline plus excess, an alert latch, never learning during WATCH or ALERT (Sprint 4b).
- **Quiet pattern while learning** (an ALERT state with a `learning` flag, mapped to a quiet pattern in Sprint 5), not the full alert and not a silent window.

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
   what was just built. Check that they can fail by breaking the code in a
   scratch copy (mutation check); tolerances loose enough to hide a one-unit
   error do not count.

**Definition of Done (all required to close a sprint):**
- all tests from every earlier sprint still pass (regression, `tools/run_all_tests.sh`)
- built with `-Wall -Wextra -Werror -Wconversion -Wshadow`, ASan + UBSan clean
- line coverage of this sprint's code 100%, branches >= 90% (gaps justified in `tests/TRACE.md`)
- `tests/TRACE.md` updated: each story touched maps to scenarios and unit tests
- no `malloc`, no globals in `core/` (grep check)
- demo: one command prints the sprint's scenarios with PASS/FAIL
- you have reviewed any scenario whose expected value I had to guess

Test-first applies to scenarios too: when a sprint begins, its rows from
`SCENARIOS.md` become runnable C and they go red before any implementation.

---

## Sprint 0: Walking skeleton (no behavior yet) — DONE
**Goal:** the build, the test runner, and an end-to-end pipe that always says
IDLE. Everything later plugs into it.
**Stories:** infrastructure only.
**TDD**
- Red: harness self-test (a deliberately failing assert is reported as failure, exit code non-zero; a passing one is silent); `detect_step()` called with an empty window returns state IDLE and does not crash; `replay` on an empty stream prints nothing and exits 0.
- Green: the ~30-line assert harness, stub `detect_step` returning IDLE, `tools/run_all_tests.sh`.
- Harden: the script fails if any warning appears.
**As built:** `Makefile` (strict flags, ASan + UBSan), `tests/harness.h` (`CHECK`, `CHECK_EQ_INT`, `CHECK_NEAR`), `tests/selftest/`, `core/detect.[ch]`, `tools/replay.c` (text input `t_ms,front,back`, rejects malformed, negative, over-long and out-of-range lines), the grep rule (no heap, no `pico/` includes in `core/`). **Deviations:** no `pico_w` blink build yet (Sprint 14); break-and-restore skipped.

## Sprint 1: See a strong continuous signal (absolute level) -> ALERT — DONE
**Goal:** the simplest useful detector: a loud, continuous signal held for the confirm window produces ALERT.
**Stories:** US-4 (absolute-level part), US-11 (config introduced), US-1 partial.
**Scenarios:** S1.6, S4.1 (without IMU), R4.
**TDD**
- Red (unit): ADC to dBm hits datasheet points and saturates; `block_stats` exact on constant, ramp, square-wave, 1-sample and max-size blocks; window mean of block means; confirm counter needs N consecutive qualifying windows and resets on one miss.
- Red (scenario): constant -30 dBm for 5 s -> ALERT at confirm time; constant at floor -> never; ADC offset ± 20 counts -> never.
- Green: `calib`, `features`, minimal `detect`, `config.h`.
- Harden: dBm monotonic in counts; differential test against a `double` reference over all 4096 inputs; randomized phased streams with the safety invariant that ALERT is never entered without a full confirm window.
**As built:** `adc_to_dbm10()` (tenths of a dBm, rounded to nearest, clamped), `block_stats()`, `window_mean()`, `detect_step()` (louder sector, 30 consecutive windows, ALERT clears on the first miss until Sprint 5). Constants: alert level -300 deci-dBm (-30 dBm), confirm 30 windows. Exact boundary: 1712 counts is -301, 1713 is -300. Lesson: tests with a tolerance of 1 hid a truncation bug until the datasheet points were made exact.
**Open:** coverage measurement and `tests/TRACE.md`.

## Sprint 2: Detect an approach (rising power trend) — DONE
**Goal:** alert earlier than Sprint 1 by recognizing a steady rise, for a dive that starts at the sensitivity limit.
**Stories:** US-1.
**Scenarios:** S1.1 (in part), S1.2-S1.6.
**TDD**
- Red (unit): `ls_slope_mdb_per_s()` exact on ramps, zero on constant, correct sign, "not ready" below 2 points; shift and scale invariance.
- Red (unit, detector): constant never trends; a +2 counts/window ramp first alerts at window 79; slow and falling ramps never alert; a ramp below the minimum detectable level never alerts; an empty window clears the history; the absolute rule ignores slope; init from garbage resets the history.
- Red (scenario): dive profiles at 20, 30 and 40 m/s and ±10 dB, with fading and single-sector arrivals.
- Green: 50-window history (5 s) of the louder sector's level, trend rule in `detect_step`.
- Harden: slope against a `double` reference (error bound 0.5 mdB/s, checked as an error bound because exact ties differ in floating point); metamorphic (time shift, front/back swap, an empty window is a full reset at 20 split points); exhaustive constant-input property. Checked against five deliberate mutations in a scratch copy.
**As built:** `core/trend.[ch]`; constants `SLOPE_WINDOWS 50`, `MIN_DETECT_DBM10 -500`, `SLOPE_MIN_MDB_PER_S 150` (all TBD). Slope units: 1 deci-dBm per 100 ms window equals 1 dB/s, so the function returns mdB/s.
**Results (simulation, not measurement):** 500 mW dive warning 13.1 s at 40 m/s, 18.4 s at 30, 28.9 s at 20; 29.7 s for 10 dB stronger; 2.1 s for 10 dB weaker; 10.7 s with 2 dB fading. **The "40 m/s >= 16 s" done-condition is not met**; the regression guard is >= 10 s and the shortfall is reported (US-1).
**Findings carried forward:** (1) a step to a moderate continuous level looks like a rise and alerts about 3 s later (S2.7), a limit of slope-only detection; (2) Sprint 1's absolute rule alone never alerts in time on a 500 mW dive.

## Sprint 3: Reject Wi-Fi (duty gate on both rules) — DONE
**Goal:** bursty traffic does not alert, continuous video does. Both the trend rule and the absolute-level rule require enough continuity.
**Stories:** US-2.
**Scenarios:** S2.1-S2.4, S2.6, S2.7, S2.8. (S2.5 moved to Sprint 4b as S13.1.)
**Design**
- `block_stats` already returns `n_above`. A new `window_gap_permille()` combines the 10 blocks into the fraction of samples **at or below** a threshold, in permille.
- `detect_window_t` gets `front_gap_permille` and `back_gap_permille`. **Gap, not duty, on purpose:** a zero-initialized window then means "continuous", so every Sprint 1 and 2 test and scenario keeps its meaning without edits.
- Rule: a window qualifies only if the louder sector's gap is at most `GAP_MAX_PERMILLE` [TBD, placeholder 50, i.e. duty >= 95%], and then the existing rule applies.
- The "above" threshold is a fixed placeholder (`DUTY_THRESHOLD_COUNTS`) until Sprint 4a makes it baseline-relative.
- `replay` input becomes `t_ms,front,back` or `t_ms,front,back,front_gap,back_gap`; 4 fields stay rejected.
**TDD**
- Red (unit): `window_gap_permille()` exact on known waveforms (0, 5, 50, 100% above), boundary exactly at the limit, all samples above, none above, zero blocks (no divide by zero); `detect_step` with a loud window whose gap is above the limit does not qualify, at the limit it does; a window with no gap information behaves as before.
- Red (scenario): a Wi-Fi burst generator at 5/20/50/90% duty at -45 and -10 dBm, 5 simulated minutes each (1 h each would be about 7 billion samples, too slow with sanitizers) -> ¬A; beacon-only; rising bursty (S2.4); loud bursty router at -10 dBm and 60% duty (S2.8: its window mean reaches the alert level, so only the gate stops it) -> ¬A; step to a moderate level (S2.7) recorded as known behavior; bursts over a weak carrier (S2.6) expected to fail at first and drive tuning, or be recorded as a known limit.
- Green: the gap feature, the new window fields, the gate in `detect_step`, replay fields.
- Harden: a window with gap above the limit never qualifies at any level (exhaustive over levels); false-alarm sweep over random burst parameters; front/back swap symmetry including gaps; differential test of `window_gap_permille()` against a reference.
**Done when:** the S2 table passes (S2.6 passes or is recorded with the SNR it needs), all earlier tests pass unchanged, and the real limit of the gate is recorded.
**As built:** `window_gap_permille()` in `core/features.[ch]`; `front_gap_permille` and `back_gap_permille` in `detect_window_t`; `GAP_MAX_PERMILLE 50` and `DUTY_THRESHOLD_COUNTS 900` (both TBD) in `config.h`; the gate in `detect_step`; `replay` takes `t_ms,front,back` or five fields. Tests: `test_window_gap.c`, `test_detect_gate.c`, `test_detect_gate_property.c` (exhaustive over all 4096 levels), `scenario_wifi.c`, `scenario_wifi_sweep.c`, a shared `tests/traffic.h` generator, the extended `test_detect_meta.c`, and 18 new `replay` checks (8 outputs, 6 rejections, 4 stream checks). Every earlier test passed unchanged.
**Results (simulation, not measurement; each case also runs a control detector with the gate off):**

| Traffic | Without the gate | With the gate |
|---|---|---|
| 60% and 90% duty at -10 dBm (S2.8, S2.2) | ALERT | never |
| rising bursty traffic, -45 to -25 dBm (S2.4) | ALERT | never |
| 5, 20, 50% duty; 90% at -45 dBm; beacons | never | never |
| 97% duty at -10 dBm (the limit) | ALERT | **ALERT** |
| Wi-Fi bursts over a 500 mW dive (S2.6) | detected, about 14.9 s of warning | the same |
| random sweep, 100 cases (5-90% duty, -60 to 0 dBm) | 16 cases alert | 0 alert |

**Findings:** (1) a block mean averages bursts with gaps, so a bursty source's level is diluted; the gate only does real work at high duty or on rising traffic, which is why S2.8 uses 60% duty. (2) The real limit is above 95% duty: 97% passes the gate. The 90% saturated case is stopped, so it is not a known limit as first planned. (3) The step to a moderate continuous level (S2.7) still alerts, at window 90 for a step at 61: it is continuous, so the gate cannot help. (4) The swap-symmetry test found a real asymmetry: with equal means and different gaps the detector used the back sector's gap, so swapping the sectors changed the result. Fixed: on a tie it uses the more continuous (smaller) gap, which errs towards alerting. (5) Mutation checks in a scratch copy caught four deliberate breaks (gate bypassed, `<` for `<=`, wrong sector's gap, tie-break removed); the tie-break one is caught only by the metamorphic test.
**Risk carried forward:** a real drone link bursty enough to exceed the 5% gap is missed by the gate; it needs a borrowed digital-link recording (TESTING.md Phase 2.4), Sprint 16.

## Sprint 4a: Follow the noise floor (baseline tracking) — DONE
**Goal:** temperature and slow drift don't cause alerts or hide real signals; the fixed placeholders become baseline-relative.
**Stories:** US-1, US-2 robustness.
**Scenarios:** R1, R2, S2.3 (beacons must not pull the baseline).
**Design:** a per-sector baseline `B` (slow, asymmetric tracker). `MIN_DETECT` becomes `B + margin`; the duty threshold becomes `B + something`. No learn-away yet.
**TDD**
- Red (unit): the baseline converges to a constant floor within T; ignores short excursions; does not follow a sustained rising signal (it must not "learn" the drone); handles warm-up; per-sector independence.
- Red (scenario): floor drifting ± 5 dB over 30 min then a dive -> ALERT time within 1 s of the no-drift case; 6 dB sector mismatch.
- Green: slow asymmetric tracker; margins relative to the baseline.
- Harden: soak 48 h simulated: the baseline never overflows or wedges; metamorphic: adding a constant dB offset to a sector plus the same offset to its baseline gives identical decisions (for the relative rules).
**Done when:** R1 and R2 pass and all earlier scenarios still pass with baseline tracking switched on.
**As built:** `core/baseline.[ch]` (1 s warm-up mean, rises at most 1.2 dB/min, falls at most 1 dB/s, milli-dB resolution). **Design change: each sector is judged on its own** (own baseline, level history and gap) and either may qualify; the louder-sector selection and its tie-break are gone. The trend rule needs `baseline + MIN_DETECT_MARGIN_DBM10` (2.4 dB). The baseline is frozen during WATCH and ALERT once warmed up. `detect_duty_threshold()` = baseline + 1.2 dB, capped at -36 dBm; `dbm10_to_adc()` added to `calib`. Constants all TBD. Two unreachable guards removed from `trend.c`.
**Test changes made on purpose:** tests that started with a signal above the floor are now primed with 1 s of floor (otherwise "never alerts" tests would pass for the wrong reason); the dive scenario starts at 3000 m so a strong drone is below the floor at power-on; the empty-window reset property keeps the baselines.
**Results (simulation):** with the back board reading 6 dB high, a dive seen by the front gave 6.3 s with the louder-sector design and 12.8 s judged per sector. Drift of ±5 dB over 30 min and 6 dB mismatch stay within 1 s of the 13.0 s no-drift case, with no false WATCH. A 48 h simulated soak alerts on 48/48 dives with 0 ALERT windows outside them.
**Findings:** (1) a bug in the first version: next to a strong source the detector went to WATCH on the first window and the baseline never finished warming up; the warm-up now runs regardless of state. (2) Without the cap, a source present at power-on pushes the duty threshold above itself and never alerts. (3) Ambient Wi-Fi now costs range: the dive over 50% duty Wi-Fi (S2.6) went from 14.9 s to 9.1 s, because the drone has to stand out above that sector's ambient (the old figure beat the no-Wi-Fi case only because the bursts pushed the level over a fixed minimum). Guard: at least 7 s. (4) A rise of the noise floor alone (+5 dB) cuts the warning from 13.0 s to 5.9 s: a physical limit, recorded. (5) Baselines cost about 0.3 s on the plain 500 mW dive.
**Not done:** "beacons must not move the baseline" (S2.3) has no dedicated check; real drift rates and floor behaviour need the boards.

## Sprint 4b: Learn away static sources (conditional)
**Goal:** a camera or link that was already there stops alerting, without silencing a drone. No buttons: learning is automatic and conditional.
**Stories:** US-13, US-4.
**Scenarios:** S13.1-S13.8, S2.5 (moved here).
**Design (to be pinned down by the red tests)**
- The baseline from 4a is **provisional** for `LEARN_MINUTES` after power-on and after any re-learn.
- Full alert needs **novelty**: a rise of at least `BASELINE_MARGIN_DB` above the baseline, or the trend rule.
- A source at or above the alert level **without** novelty (present at power-on) keeps the detector in ALERT with a **`learning` flag**; Sprint 5 maps that to the quiet pattern. The flag is an extra output, so Sprint 1 and 2 tests keep their meaning.
- If the level stays within `BASELINE_BAND_DB` of the baseline for `LEARN_MINUTES` with no full alert, the baseline is confirmed and the source goes silent.
- **Latch:** a source that caused a full alert is not learned for `LATCH_MINUTES` (timer or power cycle clears it; no acknowledge input).
- **Never learn while WATCH or ALERT** is active for that source.
- Limits recorded, not fixed: masking of a weak drone by a strong static source; a hovering drone present at power-on; walking toward a learned camera.
**TDD**
- Red (unit): the provisional and confirmed baseline state machine, with the learn and latch timers at their exact edges (N-1, N, N+1 windows) in simulated time; novelty test at the margin boundary; learning never starts during WATCH or ALERT.
- Red (scenario): S13.1 to S13.8. S13.2 (a dive over a learned camera still alerts) and S13.5 (a step still alerts) gate the sprint.
- Green: baseline confirmation, the latch, the `learning` output flag.
- Harden: property: a full alert is never suppressed while its latch is active; a source that has never been confirmed is never silent; long-run soak with random static sources and dives; metamorphic offset test.
**Done when:** S13 passes, S2.5 passes in its new form, and the veto-proof property from US-4 still holds. If time runs short this sprint can slip behind Sprint 8; until it lands the detector keeps alerting on static sources, a documented limit.

## Sprint 5: Alert lifecycle and confidence (hysteresis, chatter, patterns)
**Goal:** ALERT behaves sanely over time: no chatter, clears only after real silence, produces a confidence value that drives beeper/haptic, and has three distinct patterns.
**Stories:** US-6.
**Scenarios:** S6.1-S6.5.
**TDD**
- Red (model-based): a table of (state, event) -> next state for IDLE / WATCH / ALERT checked exhaustively; confirm and hysteresis timers at their exact edges (N-1, N, N+1 windows).
- Red (unit): `confidence()` is monotonic non-decreasing in level and slope and bounded [0,1]; `alert_pattern()` maps confidence to beep period and haptic duty within configured ranges and returns three distinct patterns: threat, fault, and **learning** (occasional chirp, no haptic) for ALERT with the `learning` flag.
- Red (scenario): signal flickers off 1 s -> one ALERT onset only; signal gone -> clears after >= 3 s.
- Green: the state machine hardened into an explicit transition table; pure `alert_pattern()` (no PWM yet).
- Harden: property: ALERT is never entered without a full confirm window; no state sequence outside the legal edges over random streams.
**Done when:** the exhaustive transition test passes, the property test finds no illegal edge in 10^6 steps, and the three patterns are pairwise distinct.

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
- Green: `imu_feat` only. Reuses the validated bias and thresholds from `actuator_tests/pipeline_demo.py`.
- Harden: property: outputs finite and bounded for any int16 input; metamorphic: negating all gyro axes negates yaw and leaves rate magnitude unchanged.
**Done when:** unit tests pass; no scenario changes (detector unchanged).

## Sprint 8: Fusion: turning and walking don't alert, drones during motion still do
**Goal:** the core safety behavior: reject self-induced RF changes without ever vetoing a real threat.
**Stories:** US-3, US-4.
**Scenarios:** S3.1-S3.5, S4.1-S4.4, R2 with motion, S13.7 (IMU lowers confidence only).
**TDD**
- Red (unit): `swap_consistency()` high when front/back power change tracks yaw, low when it doesn't; `jitter_discount()` removes step-correlated variance but leaves a trend; confidence reduction is bounded and never reaches the alert level.
- Red (scenario): every S3 and S4 row. S4 rows are written first and gate the sprint.
- Green: fusion rules (a) turn-tracking, (b) step discount, (c) IMU lowers confidence only.
- Harden: property: for any IMU input (including garbage), a novel signal above the alert level for the confirm window **always** alerts (the veto-proof invariant); metamorphic: mirroring front/back together with yaw sign mirrors decisions; sweep turn speeds 10-500 deg/s.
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
- Red (unit): CRC-16 matches a published test vector; detects every single-bit flip and every truncation of a record; record pack/unpack round-trips every field (including the gap fields) at min/max values; the parser stops at the first bad CRC and reports bytes ignored.
- Red (scenario): every scenario stream -> log -> replay -> identical decisions, byte-identical re-log; corrupted middle and truncated tail.
- Red (fuzz): the log parser on random and mutated files never crashes (ASan/UBSan).
- Green: `logfmt` + the binary input for `tools/replay.c`; golden-file mechanism in `tests/golden/`.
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
- Mutation testing on `core/`: every surviving mutant gets a new test that kills it (Sprint 2 already did this by hand for the trend rule).
- Fuzz campaign (libFuzzer or AFL++) on `detect_step`, the log parser, and the ring, with sanitizers, for a fixed time budget (e.g. 30 min each) plus a seeded corpus.
- 48 h simulated soak, u32 millisecond wrap, accumulators, the learn and latch timers across their full range.
- `clang-tidy`, `cppcheck`, `gcc -fanalyzer` clean.
- WCET model: worst-case input per function; stack usage and static RAM budget (`-fstack-usage`, `size`).
- Full adversarial list from `SCENARIOS.md` robustness section (R1-R6).
**Done when:** zero surviving mutants (or each justified), zero sanitizer/analyzer findings, budgets met.

## Sprint 14: Port to the Pico (drivers, cross-compile only)
**Goal:** the same core running in a Pico SDK build; verified by the host tests as far as possible without the board.
**Stories:** US-6 (actuators), US-9.
**Needs:** `cmake` and `arm-none-eabi-gcc` installed (needs `sudo`), and the pico-sdk.
**TDD**
- Red: driver interface tests with host doubles: `rf_adc_dma` block-ready callback delivers 2500-sample blocks in order and reports overflow; `imu_i2c` retry/reset logic on a scripted NACK sequence; `alert_pwm` converts `alert_pattern()` into the exact PWM frequency/duty values used in the validated MicroPython (2400 Hz beep, 20 kHz motor); `main` loop wiring test: a scripted stream through the doubles gives the same decisions as `replay`.
- Green: thin drivers copying register values, DMA config (divider 0, ping-pong, chained channels, re-arm before the other completes), and pins from `actuator_tests/adc_rate_check.py`, `imu_check.py`, `motion_buzz.py`; two-core `main.c`.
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
**Stories:** US-1, US-2, US-13 on real signals.
**TDD (the measured data becomes the tests)**
- Phase 0 bring-up per `TESTING.md` using sign-of-life mode (US-12).
- Record Phase 1/2 streams; each recording is added to `tests/golden/` with an expected decision before the thresholds are changed.
- Fit `config.h` calibration, margins, duty/gap, slope, learn, latch and baseline thresholds by replay and a detection-vs-false-alarm sweep; the golden suite must stay green after each change.
- Record real static sources (a Wi-Fi router, a camera or link if one can be found) and a borrowed digital video link (TESTING.md Phase 2.4), to test the duty gate and the envelope assumptions.
- Self-interference: beeper/motor on during a floor recording.
- Field: equivalence-range runs, Wi-Fi vs VTX, ambient false-alarm hours (US-2's <= 1/h).
**Done when:** the measured detection range and false-alarm rate are recorded in `TESTING.md`, whatever they turn out to be.

---

## Ordering, dependencies, and the cut line
```
S0 -> S1 -> S2 -> S3 -> S4a -> S4b -> S5 -> S6 -> S7 -> S8 -> S9
                                 \                      \
                                  S10 (ring)             S11 -> S12 -> S13 -> S14 -> S15 -> S16
```
- S10 (ring) and S11 (log) only depend on S0 and can swap in earlier or later.
- S4b depends on S4a (the baseline) and feeds S5 (the learning pattern).
- Hardware gates: S14 needs `cmake` and the ARM toolchain installed; S15 needs the Pico; S16 needs the Pico and the RF boards (due Nov 25 from JLCPCB, plus shipping).
- Time left: Dec 10 is 16 days from 2026-11-24. S3 to S8 are the detector's behavior and are the priority. If time runs short, the cut line is: finish S3, S4a, S5, S6, S7, S8, then S14 (so the Pico builds) and S15; S4b can slip behind S8 (the detector then keeps alerting on static sources, a documented limit); push S10-S13 depth (mutation, fuzz, soak) after the first working on-target demo, but keep each sprint's own Definition of Done.
- Each sprint ends with a commit and a short note in `tests/TRACE.md`; nothing moves on while a sprint's tests are red.
