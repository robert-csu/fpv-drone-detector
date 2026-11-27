# Pico W firmware: sprint plan

Updated 2026-11-26. Each sprint delivers **one working behavior** end to end
(stream in -> decision out on the host), not a set of files. Code appears
only as the minimum needed to make that sprint's tests pass; modules
(`ring`, `features`, ...) grow sprint by sprint and are never written ahead
of the behavior that needs them. Stories: `USER_STORIES.md`. Scenario
IDs (S1.1, R1, ...): `tests/scenarios/SCENARIOS.md`.

## Status

| Sprint | Status | Notes |
|---|---|---|
| 0 Walking skeleton | **done** | host build is a `Makefile`; the `pico_w` CMake target moved to Sprint 14 (cmake and the ARM toolchain are not installed); break-and-restore check skipped by choice |
| 1 Strong continuous signal | **done**, committed | coverage and `tests/TRACE.md` done on 2026-11-26 |
| 2 Rising trend | **done** | the 16 s target is not met in simulation (13.1 s at 40 m/s); see Sprint 2 |
| 3 Reject Wi-Fi (duty gate) | **done** | the gate stops 60% and 90% duty at -10 dBm and rising bursty traffic; the real limit is above 95% duty; see Sprint 3 |
| 4a Baseline tracking | **done** | per-sector baselines; drift and 6 dB mismatch stay within 1 s; see Sprint 4a |
| 4b Signals add (test model) | **done** | 500 mW dive 12.8 s -> 15.5 s from the model alone; see Sprint 4b |
| 4c Quiet level between bursts | **done** | dive over Wi-Fi 3.6-12.4 s -> 15.5 s in simulation; see Sprint 4c |
| 4d 75% gate for rising signals | **done** | 80% digital dive: missed -> 12.5 s in simulation; see Sprint 4d |
| 4e Evidence counter | **done** | dive with a dropout every 2 s: missed -> 14.5 s in simulation; see Sprint 4e |
| 4f Wobble margin | **done** | slow 1-2 dB wobble: 58-150 false alarms/h -> 2-6; 500 mW dive 15.5 -> 19.5 s (simulation); see Sprint 4f |
| 5 Tiered alerts | **done** (host) | tiers, patterns, outputs; see Sprint 5 |
| 6 Sector faults | **done** (host) | dead, railed or flat sector is ignored and reported; see Sprint 6 |
| 7 IMU features | **done** (host) | turn and walking detection; see Sprint 7 |
| 8 Fusion | **done** (host) | motion can lower an alert to tier 1, never silence it; see Sprint 8 |
| 9 IMU failure | **done** (host) | radio only after 5 s, confirm window doubled; see Sprint 9 |
| 14 Port to the Pico | **done** (build only) | `fpv.uf2` builds; never run on hardware |
| Soak readiness | **done** (host) | watchdog, restart cause, flash log; see Soak readiness |
| 10 No data loss | part | lost DMA blocks counted; no queue |
| 11 Record and replay | part | flash log with checksums and text records; replay of a dump is approximate |
| 12 Sign-of-life | **done** (host) | `m` over USB; see Sprint 12 |
| 13 Robustness | **done** (host) | one bug found and fixed, test gaps closed; see Sprint 13 |
| 15 On the real Pico | to do | from 2026-11-28 |
| 16 RF boards and field | to do | waiting for the boards |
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

**Answered later on 2026-11-25:**
- A short buzz lasts **10 s**, then silence until the signal gets 3 dB stronger.
- A signal that rose and then holds buzzes for **30 s**, then silence.
- Walking toward a router or camera is **tier 1**.
- **Fault handling is required for the 48 h soak:** sensor unplug, power off, any other fault.

**Defaults in the code that were suggested but not explicitly confirmed:** tier 2 = rising (>= 0.15 dB/s), tier 3 = rising >= 0.8 dB/s; while walking a rise stays tier 1 below 1.0 dB/s; no "all clear" cue.
**48 h soak setup (answered 2026-11-25):** the Pico runs **on its own**, powered by a portable battery bank that is charging the whole time, except for one outing into town. No laptop records it, so the log must live in the Pico's flash.
**Open:** alarm rates when walking in a city (see below).
**Pairs this hardware cannot tell apart:** a camera at power-on and a hovering drone; walking to a camera and walking to a drone.
**Power (2026-11-26):** the prototype is powered externally; there is no built-in battery, so battery runtime is out of scope.
**Fallback radio (2026-11-26):** the custom boards may not arrive in time. Backup: one AD8317 module and one antenna per device (Pico: front sector only), antennas due 11/28, modules 12/2. The firmware changes are to be made on a `backup-ad8317` branch.
**City walking is unsolved.** Simulated alarm rates ran from 0 to over 50 per hour depending almost entirely on assumed numbers of steady sources and Wi-Fi activity. Several extra filters were tried and rejected: each cut alarms only by also losing drones. Real walking recordings (Sprint 16) come before any redesign. An untested idea: look for the analog video line rate (about 15.7 kHz) in the detector output.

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

## Sprint 5: Tiered alerts — DONE (host)
**Goal:** three tiers, a short buzz for static sources, no chatter.
**Stories:** US-6, US-13.
**As built:** `core/alert.[ch]` (tiers), `core/pattern.[ch]` (outputs), `detect_t.level` and `.slope`, `drivers/alert_out.[ch]`.

| Tier | Output | When |
|---|---|---|
| 1 | buzz 0.2 s each second | alerting but not rising: 10 s, then silent; after a rise that holds: 30 s, then silent |
| 2 | constant buzz, beep once a second | rising |
| 3 | constant buzz, beep 4 times a second | rising >= 0.8 dB/s |
| fault | three short beeps, every 10 min | a sensor is DEGRADED |

Tiers go up at once and down only after 3 s. A silenced signal wakes only if 3 dB stronger, or is forgotten after it is gone for 3 s.
**Tests:** `test_alert.c`, `test_pattern.c`, `test_detect_report.c`, `scenario_tiers.c`.
**Results (simulation):** camera at power-on: 10 s gentle buzz in 10 minutes, no beep. 500 mW dive: tier 2 from 19.6 s out, tier 3 from 6.7 s. Hovering at 100 m after the dive: 36 s buzz, then silent.
**Known costs:** a source switching on nearby looks like a rise, so it beeps briefly and then buzzes for 30 s (35 s of 300 in a scratch run). A drone that arrives and hovers goes silent after about half a minute.
**Not done:** flyby and drone-hovering-at-power-on have no tier scenario of their own.

## Sprint 6: Sector faults (DEGRADED) — DONE (host)
**Goal:** a dead, stuck or flat sector is detected, isolated and reported as a fault, not a threat.
**Stories:** US-5.
**As built:** `core/health.[ch]`; low (mean < 400 counts), railed (>= 4000) or flat (max - min <= 1 over a window); DEGRADED after 5 bad windows (0.5 s), trusted again after 20 good ones. The window builder sets `front_flat`/`back_flat`; records and `replay` carry them (10 fields). A DEGRADED sector is skipped and restarts fresh; both DEGRADED gives state DEGRADED. The ADC pins have internal pull-downs so an unplugged board should read near 0.
**Tests:** `test_health.c`, `test_detect_health.c`, replay cases.
**Not verified:** every threshold, and that the pull-down makes an unplugged input read low (Sprint 15). Backward timestamps (R5) are not tested.

## Sprint 7: IMU features — DONE (host)
**Goal:** reliable wearer-motion measurements.
**Stories:** US-3.
**As built:** `core/imu_feat.[ch]`, integer only: gyro bias from 1 s of stillness; turning rate about the vertical for any device orientation; "turned" = 45 degrees within 2 s; walking = 4 steps in a row. Settings assume +-8 g and +-1000 deg/s.
**Tests:** `test_imu_yaw.c`, `test_imu_motion.c`, `scenario_imu_hard.c`, `scenario_motion_rf.c`.
**Found by the harder scenarios and fixed:** 6 and 12 Hz vibration counted as walking (now three too-fast peaks in a row clear the step count); the "down" estimate is no longer updated during falls and impacts.
**Handling the motor:** step detection pauses while the motor runs and for 0.3 s after, keeping the last verdict.
**Limits:** all motion shapes are synthetic. A drop briefly reports a turn.

## Sprint 8: Fusion — DONE (host)
**Goal:** lower alerts the wearer's own motion explains, without ever hiding a threat.
**Stories:** US-3, US-4.
**As built:** `core/fusion.[ch]`, `drivers/imu_i2c.[ch]`. Only an alert that *starts* now can be blamed on the wearer. Turn: for 8 s, tier 1 unless 3 dB above the strongest level of the 30 s before the first turn. Walking: tier 1 until the rise reaches 1.0 dB/s. Fusion can only lower to tier 1.
**Tests:** `test_fusion.c` (including 200,000 random steps showing it never silences or raises), `scenario_fusion.c`, `scenario_fusion_hard.c`.
**Found by the harder scenarios and fixed:** repeated turns while a drone approached moved the "before the turn" mark up with it (first beep fell from 19 s to 7 s).
**Results (simulation):**

| Case | Without fusion | With |
|---|---|---|
| turning near a camera, 10 min | 4.7 s beeping | 0 s |
| walking up to a camera | 25.5 s beeping | 0.7 s |
| turn and sprint from a source | 3.7 s beeping | 0 s |
| 30 min wandering between two cameras | 183 s beeping | 88 s |
| dive while standing | 19.0 s | 19.1 s |
| dive just after a turn | 19.5 s | 13.2 s |
| **dive while walking (first beep)** | 19.2 s | **5.4 s** (gentle buzz from about 19 s) |
| 10 dB weaker drone while walking | 7.0 s | 3.1 s |

**Changed from the plan:** front/back swap matching and step-jitter discounting were not built.

## Sprint 9: IMU failure mode — DONE (host)
**Goal:** the IMU going away degrades the device gracefully.
**Stories:** US-8.
**As built:** `core/imu_health.[ch]`; 3 bad reads (failed, or identical for 0.5 s) start resets every 0.5 s; after 5 s: LOST, fusion off, confirm window doubled (`detect_set_imu_lost`), fault chirp; 20 good reads restore it.
**Tests:** `test_imu_health.c`, `test_detect_confirm.c`, `scenario_imu_failure.c`.
**Results (simulation), first beep before arrival:** working 19.7 s; 0.2 s dropout 19.2 s; absent, frozen or dying mid-dive about 16 s; random garbage with false turns 13.6 s.
**Limits:** random garbage is not recognized as a fault (it can only lower alerts to tier 1). `replay` does not know the IMU was lost, so it uses the 3 s window. That the loop never hangs relies on I2C timeouts and is not tested.

## Soak readiness — DONE (host)
**Goal:** the 48 h soak can survive a hang or power cut and leaves evidence.
**Stories:** US-5, US-7, US-10.
**As built:** `core/logfmt.[ch]` (32-byte entries with CRC-16, an append-only area), `core/soak.[ch]` (what to keep, USB commands), `drivers/flash_log.[ch]`, a 2 s watchdog in `main.c`.
- **Events area, 128 KB (4096 entries):** each start with its cause (power-on, watchdog, after erase) and a start number, tier changes, sensor faults and recoveries, an hourly status.
- **Windows area, 1 MB (32768 entries, about 54 minutes):** full records while the IMU says the wearer is walking, and 10 s when tier 2 or 3 begins. When full it stops, so nothing earlier is overwritten.
- **Over USB:** `d` sends the log; the word `ERASE` restarts and wipes it. Erasing happens only before capture starts; single-page writes happen during capture.
**Tests:** `test_logfmt.c` (published CRC value, every single-bit error, torn writes, random entries), `test_soak.c`.
**Before first use:** type `ERASE` once; the flash may still hold old MicroPython files.
**Limits:** saved windows have gaps, so replaying a dump shows what the signals did but does not reproduce the Pico's decisions; the IMU is not recorded; a full log area is not reported.
**Not verified:** the flash driver, watchdog, restart cause and write timing have never run on hardware.
**Check early:** some battery banks switch off at low current, or blink their output when the charger is plugged or unplugged. Either would restart the Pico during the soak.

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

## Sprint 12: Sign-of-life and testable application — DONE (host)
**Goal:** a board bring-up mode, and tests for the decisions that were buried in `main.c`.
**Stories:** US-6, US-8, US-12.
**As built:**
- `core/app.[ch]` holds everything the firmware decides: fault chirps, switching fusion off, what is printed and logged, IMU resets, the outputs. `app/main.c` only moves data between the drivers and it.
- `core/monitor.[ch]`: sending `m` over USB replaces the records with one line a second giving each sector's voltage, level and health, the IMU yaw and whether it sees walking.
- Sending `t` forces tier 1, 2, 3, then off, for 30 s at most, to check the beeper and motor.
**Tests:** `test_app.c` (with the hardware replaced by lists of what it was asked to do), `test_monitor.c`.
**Not built:** the planned audit that fails on a threshold written outside `config.h`; `test_requirements.c` only pins the promised values.

## Sprint 13: Robustness gate — DONE (host)
**Goal:** prove the core, not just exercise it. No new features.
**Results (2026-11-25):**

| Check | What ran | Result |
|---|---|---|
| static analysis | cppcheck, clang-tidy (bugprone, cert, analyzer), gcc -fanalyzer | one real bug: `replay` wrapped numbers too big for 32 bits, so 4294969010 was read as 1714 (a strong signal). Fixed with new replay tests. Remaining warnings: ignored `fprintf` results and one repeated branch in `alert.c` |
| fuzzing (libFuzzer, ASan, UBSan) | four targets, 150 s each: window pipeline, raw samples, IMU, log entries; about 2.8 million runs | no crashes, overflows or broken invariants |
| mutation testing | single changes to `core/` and `config.h` | **being re-measured:** the first run reported 91%, then 99%, but it did not check that unbroken tests pass and is too high |
| memory | ARM build | static RAM about 40 KB of 264 KB; largest stack frame 448 bytes (`main`) of a 2 KB stack |

**Gaps the mutations found (tests were missing, the code was right):** a rise seen only between Wi-Fi bursts was never checked to reach the tier logic; the exact IMU limits (45 degrees, 2 s, step re-arm and spacing, motor settle, ignoring falls and impacts); and values that were promised, such as giving up on the IMU after 5 s, which could be changed without any test failing. Added: `test_detect_report_quiet.c`, `test_imu_edges.c`, `test_requirements.c`.
**The 5 survivors:** four changes that behave identically, and the IMU reset interval (tuning only).
**Not done:** worst-case execution time and real stack depth (including `printf`) need the Pico; backward timestamps (R5) are untested. The checks can be repeated with `make fuzz` and `make mutate`.

## Sprint 14: Port to the Pico — DONE (build only)
**Goal:** the same core running in a Pico SDK build.
**Stories:** US-6, US-9.
**As built:** `CMakeLists.txt`; `app/main.c` (one core); `drivers/rf_adc` (DMA ping-pong, re-armed in the interrupt, pins and divider as in `adc_rate_check.py`), `alert_out`, `imu_i2c`; `core/window.[ch]` (samples to windows), `core/blocks.[ch]` (which DMA block to read, how many were lost), `core/record.[ch]` (one text line per window; `replay` reads it and skips `#` lines). About 46 KB of program and 40 KB of RAM.
**Changed from the plan:** GPIO14 and 15 share a PWM unit, so the motor is switched on and off and only the beeper uses PWM. The wiring between drivers and logic is tested through `core/app` since Sprint 12; the drivers themselves have no host tests, and there is no wiring test against `replay`. The Pico build is not part of `run_all_tests.sh`.
**Not verified:** nothing has run on a Pico.

## Sprint 15: On-target verification (needs the Pico, not the RF boards)
**Goal:** everything the host can't see.
**Stories:** US-7, US-8, US-9 on real hardware.
**TDD (hardware-in-the-loop: write the pass criterion first, then run)**
- Status line every 10 s: `blocks` up by 1000, `lost=0`, `overflows=0`, `worst_us` < 5000 (over 10000 means samples are corrupted).
- Fake detector: potentiometer on GPIO26, GPIO27 to GND through 1 k: the front field follows the knob, the back stays near 0.
- Unplug an RF input: `# WARN ... reason=low` within 1 s.
- IMU: `imu calibrated` after 1 s of stillness; unplug it mid-run: `lost` stays 0, `imu DEGRADED` after 5 s, recovery after replugging.
- Beeper and motor firing: no I2C errors, and the radio readings do not move.
- Replay a captured log on the host: same states as the Pico.
- Reset and power: a hung loop is caught by the watchdog; behavior after a power pull.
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
done (host):   S0 S1 S2 S3 S4a-f S5 S6 S7 S8 S9 S12 S13 S14, soak readiness
optional:      S10 only if S15 shows lost blocks
needs Pico:    S15                       (from 2026-11-28)
backup:        AD8317 one-sector build on its own branch (modules 12/2)
needs boards:  S16, walking recordings, the line-rate test, then the 48 h soak
```
- Dec 10 is the deadline. S15 and S16 matter most.
- The soak itself takes 48 hours, so it has to start by about Dec 7 at the latest.
- **Deferred:** the small-rise rule (needs real recordings).
- `make test`, `make coverage`, `make fuzz` and `make mutate` repeat the checks.
