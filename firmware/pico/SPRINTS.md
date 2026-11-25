# Pico W firmware: sprint plan

Updated 2026-11-25. Each sprint delivers **one working behavior** end to end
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
| 4b Signals add (test model) | **done** | 500 mW dive 12.8 s -> 15.5 s from the model alone; see Sprint 4b |
| 4c Quiet level between bursts | **done** | dive over Wi-Fi 3.6-12.4 s -> 15.5 s in simulation; see Sprint 4c |
| 4d 75% gate for rising signals | **done** | 80% digital dive: missed -> 12.5 s in simulation; see Sprint 4d |
| 4e Evidence counter | **done** | dive with a dropout every 2 s: missed -> 14.5 s in simulation; see Sprint 4e |
| 4f Wobble margin | **done** | slow 1-2 dB wobble: 58-150 false alarms/h -> 2-6; 500 mW dive 15.5 -> 19.5 s (simulation); see Sprint 4f |
| 5 Tiered alerts | next, needs answers | rewritten 2026-11-25 |
| 6 Sector faults | to do | moved after 8 |
| 7 IMU features | to do | |
| 8 Fusion, including the turn rule | to do | turn rule prototyped in simulation |
| 9 to 16 | to do | |
| Learn away static sources | **replaced, not built** | a short tier-1 buzz takes its place (see Decisions) |
| Small-rise rule | deferred | needs real recordings |

## Decisions (2026-11-24)

- **No extra hardware and no buttons.** Software on the existing sensors only.
- **Duty gate applies to both rules** (absolute-level and trend).
- **Static strong sources are learned away**, conditionally: baseline plus excess, an alert latch, never learning during WATCH or ALERT (Sprint 4b).
- **Quiet pattern while learning** (an ALERT state with a `learning` flag, mapped to a quiet pattern in Sprint 5), not the full alert and not a silent window.

## Decisions (2026-11-25, newer; these win over 2026-11-24 where they differ)

From the user's review of simulated scenarios:
- **Ambient sources should not alert.** If one does (a close camera at power-on), buzz only, no beep, and only for a short time.
- **A digital dive at 80% duty must alert.** (40% and 60% were not asked to change.)
- **A dive near a camera must alert sooner.**
- **A drone already hovering at power-on, and walking toward a hovering drone, must alert.**
- **Three tiers:** 1 = rhythmic buzz (lowest); 2 = constant buzz and slow beep; 3 = constant buzz and fast beep (highest). Flyby and arrive-then-hover belong in this system.
- **Gate for rising signals: 75% duty** (Sprint 4d); strong steady signals stay at 95%.
- **Evidence counter and wobble margin added** (Sprints 4e and 4f).
- **Turn rule added** (Sprint 8): an alert explained by the wearer's own turn drops to tier 1. The IMU never silences.

**Proposed, not yet confirmed:** tier 1 = strong but not approaching (present at power-on, appeared suddenly, or explained by a turn); tier 2 = rising slowly; tier 3 = rising at 0.5 dB/s or more.
**Open:** how long a "short" buzz lasts (10 s suggested); whether it is silent or reminds afterwards; which tier walking toward a source gets.
**Pairs this hardware cannot tell apart:** a camera at power-on and a hovering drone; walking to a camera and walking to a drone.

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

## Sprint 4b: Signals add (test model) — DONE
**Goal:** the synthetic tests add powers (floor, drone, camera, Wi-Fi) instead of keeping the strongest.
**Why first:** the old scenarios took the maximum, which is not how RF behaves. Judging new features against it would be judging them against a known error.
**TDD**
- Red (unit): the test helper that combines levels: equal powers give +3 dB, a signal 10 dB below adds about 0.4 dB, order does not matter, a very weak signal changes nothing.
- Green: use it in the scenario generators; record the changed numbers.
**As built:** `tests/power.h` (`add_dbm()`, `add_counts()`; 0 counts means "no source"), `tests/unit/test_power.c`; used by `traffic.h`, `scenario_dive.c`, `scenario_drift.c` and the dive in `scenario_wifi.c`. The `Makefile` links `-lm` for unit tests and rebuilds when a header changes. Nothing in `core/` changed.
**Test change made on purpose:** the R2 drift cases (one sector sees the dive) are now compared with a one-sector run without drift, not the two-sector run. Two sectors get two chances, which now matters (16.9 s against 16.2 s). The 1 s tolerance is unchanged.
**Results (simulation, not measurement; same detector, only the model differs):**

| Case | Strongest wins | Powers add |
|---|---|---|
| 500 mW dive, 40 m/s | 12.8 s | 15.5 s |
| 500 mW dive, 30 and 20 m/s | 18.1 and 28.4 s | 20.4 and 29.1 s |
| 10 dB stronger | 45.9 s | 35.3 s |
| 10 dB weaker | 2.1 s | 3.8 s |
| back sector only, front sector only | 12.9 and 12.8 s | 15.6 and 15.7 s |
| 2 dB fading | 10.2 s | 12.8 s |
| over 50% Wi-Fi (S2.6) | 9.1 s | 8.8 s |
| floor alone +5 dB | 5.9 s | 8.6 s |

**Findings:** (1) not everything improved: a strong distant drone now rises out of the floor gradually, so its slope passes the threshold later. (2) **The 16 s target is still not met** (15.5 s), and the model itself is unverified: whether signals add on top of the 0.69 V floor must be measured on the boards. (3) The prototype figures quoted in Sprints 4c to 4f came from a separate scratch simulation (16.1 s for this dive) and will not match the repo tests exactly.

## Sprint 4c: Quiet level between bursts — DONE
**Goal:** Wi-Fi stops costing warning time.
**Stories:** US-1, US-2.
**Design:** a low percentile (5th) of each window's samples, per sector, fed through the same rules as the mean level. Coarse bins to save RAM; integer only.
**TDD**
- Red (unit): the percentile exact on known blocks (all equal, two levels at 4/96, 5/95 and 6/94, empty, full-scale); the bin rounding.
- Red (unit, detector): a quiet level alerts under a bursty mean; a quiet floor never does; an empty window clears the quiet history; 0 means "not measured".
- Red (scenario): dive with 30% and 50% Wi-Fi, including a louder one, keeps the no-Wi-Fi warning; every ambient case stays as it was.
- Harden: property: at least 95% of samples are at or above the quiet level. (An earlier version of this plan said "the quiet level never exceeds the mean"; that is not always true.)
**As built:** `level_hist_t`, `hist_clear()`, `hist_add()`, `hist_percentile()` in `core/features.[ch]`; `QUIET_PERMILLE 50`, `HIST_SHIFT 2` (4 counts, about 0.1 dB, per bin) in `config.h`; `front_quiet` and `back_quiet` in `detect_window_t` (0 = not measured, so older tests are unchanged); a second `sector_t` per sector in `detect_t`, judged with gap 0 and sharing the confirm counter; `traffic.h` computes the quiet level. Tests: `test_histogram.c`, `test_detect_quiet.c`, `scenario_quiet.c`.
**Results (simulation, not measurement):**

| Case | Mean level only | With quiet level |
|---|---|---|
| 500 mW dive, no Wi-Fi | 15.5 s | 15.5 s |
| 30% Wi-Fi at -45 dBm | 12.4 s | 15.5 s |
| 50% Wi-Fi at -45 dBm | 8.9 s | 15.5 s |
| 50% Wi-Fi at -35 dBm | 3.6 s | 15.5 s |
| S2.6 (dive starts at 1500 m) | 8.8 s | 14.1 s |
| 100-case Wi-Fi false-alarm sweep | 0 alerts | 0 alerts |

**Costs and limits:** one histogram is about 2 KB (one per sector on the device), plus two more `sector_t` in `detect_t`. It needs gaps of at least 5% in a window and does nothing for a bursty digital drone. Wi-Fi no longer hides a steady source either, so a camera whose level rises can alert through it. `tools/replay.c` does not read the quiet fields yet (needed by Sprint 11).
**Not done:** fuzzing the histogram (Sprint 13) and the time budget on the Pico (Sprint 15).

## Sprint 4d: 75% gate for rising signals — DONE
**Goal:** a digital video dive at 80% duty alerts (scenario D5).
**Stories:** US-1, US-2.
**Design:** the trend rule accepts a gap up to `GAP_MAX_RISING_PERMILLE 250` (duty >= 75%, untested on real links). The absolute-level rule keeps `GAP_MAX_PERMILLE 50`.
**TDD**
- Red (unit): gap boundaries for both rules (50/51 for absolute, 250/251 for rising); a strong steady window with gap 51 to 250 does not qualify by level alone.
- Red (scenario): D5 (80% duty dive, irregular bursts) alerts; a router already 80% busy at power-on never alerts.
- Green: the second constant and the split condition in `detect.c`.
- Harden: property: a rising signal with any gap above 250 never alerts.
**As built:** `sector_qualifies()` returns `strong || approaching`, each with its own gap limit. Tests: `test_detect_rising_gap.c`, `scenario_digital.c`. Every analog dive, Wi-Fi and drift number is unchanged.
**Tests changed on purpose:** the rising-ramp cases in `test_detect_gate.c`, `test_detect_gate_property.c` and `replay_skeleton_test.sh` assumed one gate; they now use a gap above 250. The constant-level gate tests are unchanged.
**Results (simulation, not measurement; irregular 0.2-5 ms bursts):**

| Case | Result |
|---|---|
| 500 mW dive at 90% duty | 14.3 s of warning |
| 500 mW dive at 80% duty (D5) | 12.5 s (missed before) |
| 500 mW dive at 70% or 60% duty | missed |
| router 80% busy from power-on, 5 min | no alert |
| walking to a 60% busy router | no alert |
| **walking to an 80% busy router** | **26 s in ALERT** |
| 100-case Wi-Fi false-alarm sweep | 0 alerts |

**Why 75 and not 80 (gate sweep):** with irregular bursts a source passes only if its duty is about 5 points above the gate, so an 80% gate misses the 80% dive.
**Known costs:** the gate cannot tell a drone from a router, so walking toward a busy router alerts; this breaks the "ambient only buzzes briefly" decision until tiers exist (Sprint 5), and which tier it gets is open. A router at 80% or more that starts downloading while the wearer stands still alerts for about 2 s (from the sweep; no repo test). Real digital-link duty cycles are unknown: measure one (TESTING.md Phase 2.4).

## Sprint 4e: Evidence counter — DONE
**Goal:** one noisy window no longer throws away the evidence gathered so far.
**Stories:** US-1.
**Design:** a qualifying window adds 1 (up to `CONFIRM_WINDOWS`); any other window subtracts `MISS_PENALTY 3`, not below 0. ALERT still needs the count at 30. The count only climbs when more than 75% of windows qualify.
**TDD**
- Red (unit): exact count after hit/miss sequences; floor at 0 and cap at 30; 3 hits per miss never reaches ALERT, 4 hits per miss does; an empty window costs a miss and still clears the history; random hit/miss streams against a reference model.
- Red (scenario): a dive with one broken window now and then.
- Green: the counter change in `detect_step`.
- Harden: property: ALERT is never entered with fewer than 30 qualifying windows.
**As built:** tests `test_detect_evidence.c`, `scenario_dropouts.c`.
**Tests changed on purpose** (they expected a miss to reset the count): `test_detect_level.c` (three cases), `test_detect_gate.c` (the bursty window), `test_detect_meta.c` (the fresh detector now copies the count and state after an empty window), `test_detect_random.c` (an empty window takes the penalty off instead of forcing IDLE).
**Results (simulation, not measurement), 500 mW dive at 40 m/s with one window failing the gate:**

| One broken window in | Reset on a miss | Evidence counter |
|---|---|---|
| never | 15.7 s | 15.7 s |
| 40 | 15.3 s | 15.3 s |
| 20 (every 2 s) | missed | 14.5 s |
| 10 | missed | 13.4 s |
| 5 | missed | 4.6 s |
| 4 | missed | missed |

The 2 dB fading dive went from 12.8 s to 13.2 s. Clean dives, Wi-Fi, router and soak results are unchanged.
**Limits:** one miss still moves ALERT back to WATCH, so chatter remains for Sprint 5. The baseline stays frozen until the count is back at 0, which now takes longer.

## Sprint 4f: Wobble margin — DONE
**Goal:** a source that wobbles slowly stops causing false alarms; a quiet one allows an earlier alert.
**Stories:** US-1, US-2.
**As built (per sector, integer only):** `core/wobble.[ch]` keeps the last 150 levels (15 s) and, while IDLE, learns the average and mean absolute deviation of the 1 s average from about 14 to 15 s ago. After 100 learned values (about 25 s after power-on) the threshold is the average + 3 x deviation, kept between 1.2 and 4 dB; before that, baseline + 2.4 dB. A rising window then needs the 1 s average at the threshold **and** the current window no more than 0.6 dB under it. The strong-signal rule is unchanged. All constants are `WOBBLE_*` in `config.h`, TBD. Tests: `test_wobble.c`, `test_detector_wobble.c`, `scenario_wobble.c`.
**Changes from the prototype, both found by repo tests:** (1) judging the 1 s average alone let windows that had dropped back to the floor count (48 false ALERT windows in the soak test); (2) without a cap, repeated rises counted as wobble and hid later ones (one stream fell from 3,884 ALERT windows to 89).
**Test changed on purpose:** `test_detect_meta.c` copies the learned wobble to the fresh detector, as it does the baseline.
**Results (simulation, not measurement; settings tuned in simulation):**

| Case | Before | After |
|---|---|---|
| slow wobble 0.5 dB, false alarms per hour | 0 | 0-1 |
| slow wobble 1 / 2 dB, false alarms per hour | 58-68 / 147-150 | 2-4 / 3-6 |
| 500 mW dive at 40, 30, 20 m/s | 15.5, 20.4, 29.1 s | 19.5, 22.9, 29.6 s |
| 10 dB stronger, 10 dB weaker | 35.3, 3.8 s | 36.2, 7.4 s |
| 2 dB fading | 13.2 s | 20.0 s |
| digital dive at 80% duty | 12.5 s | 16.9 s |
| dive with 50% Wi-Fi | 15.5 s | 18.9 s |
| walking to an 80% busy router | 26.0 s | 26.3 s in ALERT |

**19.5 s is the first simulated result above the 16 s target. It does not show the device meets it:** the settings were tuned on simulated wobble and the signal model is unmeasured.
**Costs and limits:** next to a -48 dBm source swinging by 2 or 4 dB with an 8 s period the dive warning is 7.8 or 6.6 s (11.6 s next to a steady one; a scratch comparison without 4f gave 15.5 s for 2 dB). `detect_t` grows from 472 to 1752 bytes. The earlier prototype results for turning and pacing near a camera have not been re-run against this design.

## Sprint 5: Tiered alerts (replaces the old lifecycle sprint and learn-away)
**Goal:** three tiers, a short buzz for static sources, no chatter.
**Stories:** US-6.
**Needs first:** answers to the open questions in Decisions.
**TDD**
- Red (model-based): state and tier transition table, timers at their exact edges (short-buzz time, hysteresis).
- Red (unit): `alert_pattern(tier)` returns three distinct beeper/motor patterns, with tier 1 using no beep; a separate fault pattern.
- Red (scenario): camera at power-on: tier 1 for the short time only; hovering drone at power-on: alerts; rising slowly: tier 2; dive: tier 3; flyby rises then clears; arrive-then-hover.
- Harden: property: a dive is never given tier 1 only; no ALERT without a full confirm window.
**Done when:** every row of the user's scenario answers has a test.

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
**Turn rule (decided 2026-11-25, build this first).** A turn is 45 degrees or more within 2 s (gyro rate about the gravity axis from the accelerometer; the MPU-6050 has no magnetometer, which is fine over a few seconds). For 8 s after a turn, an alert that begins then is **tier 1** if neither sector is more than 3 dB above the strongest level of the 30 s before the turn; anything stronger upgrades at once. Nothing is silenced. All three numbers are untuned placeholders.
- Red (unit): yaw integration with bias removed; the 45 degree edge; the 8 s hold edges; the 3 dB edge; upgrade during the hold; any device orientation.
- Red (scenario): turning and pacing near a camera give tier 1; dives while still, walking and turning still reach the full tier.
- **Prototype result (simulation):** turning near a camera 36 s of full alarm becomes 0 s (all tier 1); pacing 169 s becomes 6 s full; no drone missed; turning away just before the alert delays the full tier by 3.2 s; walking past or up to a camera is unchanged.
- Needs Sprint 7 (IMU features).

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
done: S0 S1 S2 S3 S4a S4b S4c S4d S4e S4f
next: S5 -> S7 -> S8 -> S6 -> S9
then: S14 -> S15 -> S16        (S10 to S13 can slot in when there is time)
```
- Hardware gates: S14 needs `cmake` and the ARM toolchain installed; S15 needs the Pico; S16 needs the Pico and the RF boards.
- Time left: Dec 10 is 15 days from 2026-11-25. Rough estimates: S4b 1 h, S4c 1.5-2 h, S4d 1 h, S4e 1 h, S4f 2-3 h, S5 1.5-2.5 h, S7 1.5-2.5 h, S8 2.5-4 h, S14 3-6 h, S15 2-4 h.
- If time runs short: drop S4f before anything below. S4b, S4c, S5, S14, S15 give a demonstrable device; S7 and S8 give the IMU fusion the course requirement asks for (two sensors in one decision), so do not drop them.
- **Deferred:** the small-rise rule (helps a dive past a camera, 0.3 s to 7.4 s, only after about 20 s standing still; tuned on simulations).
- Each sprint ends with a commit and a short note in `tests/TRACE.md` (still not written); nothing moves on while a sprint's tests are red.
