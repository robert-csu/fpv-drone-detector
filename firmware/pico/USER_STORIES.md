# Pico W firmware: user stories

Updated 2026-11-26, after soak readiness and Sprint 13. Simulated numbers are as of that point.
Every test (unit, scenario, property, ...) names the story it covers (`US-n`);
`tests/TRACE.md` (not yet written) shows any story with no test. Numbers come
from CLAUDE.md, DESIGN.md and TESTING.md; anything marked **[TBD]** is a
placeholder to be fitted on real recordings (Phase 1/2) and is *not* a result.
**Nothing below has run on real hardware yet.**

Vocabulary: **sector** = one RF board (front = ADC0/GPIO26, back = ADC1/GPIO27).
**Block** = 10 ms of ADC samples. **Window** = 100 ms (10 blocks). **Confirm
window** = 3 s of evidence before ALERT (a qualifying window adds 1, any other
takes 3 off). **Absolute-level rule** = signal at or above a fixed strong level.
**Trend rule** = signal above a learned margin whose 5 s least-squares slope is
rising. **Duty / gap** = fraction of samples above / at-or-below a threshold
within a window. **Quiet level** = the 5th percentile of a window's samples,
the level between bursts. **Baseline** = a slow estimate of a sector's ambient
level. **Tier** = how urgently the device reports an alert (US-6).

## Constraints and decisions

- **No extra hardware and no buttons** (decided 2026-11-24). Only the existing
  sensors (2 patch antennas + LTC5582 detectors, MPU-6050), beeper and motor.
  So no polarization ratio, no band-split filters, no mute or acknowledge input.
- **Duty gate:** strong steady signals need 95% duty, rising signals 75%.
- **Static sources get a short buzz, then silence** (US-13). The earlier plan to
  "learn them away" was replaced on 2026-11-25 and never built.
- **Motion may lower an alert to tier 1 but never silences it** (US-4).
- **Fault handling is required for the 48 h soak** (US-5, US-8).
- **Soak setup:** the Pico runs on its own on external power that stays connected, except for one outing into town. Its log must be kept in flash.
- **No built-in battery** (decided 2026-11-26): the prototype is powered externally.
- **Fallback radio:** if the custom boards are late, one AD8317 module and one antenna (front sector only), with much shorter range and no direction.
- Hardware physics limits that no software fixes: an energy detector adds
  powers, so a drone much weaker than a nearby static source is masked; a
  hovering drone present from power-on is indistinguishable from a camera;
  walking toward a camera looks like a slow approach.

## Civilian (wearer)

### US-1 Warn me when a drone's video link rises toward me
- Given a continuous 5.8 GHz signal whose power rises steadily (a dive)
- Then state reaches ALERT within the confirm window once the trend rule qualifies [all thresholds TBD]
- **Design target:** >= 16 s of warning for a 500 mW drone at 40 m/s (800 m)
- **Simulated** (dive starting at 3000 m; free-space loss, signal power added to a flat floor at 0.69 V; not a measurement):

| Case | Alert range | Warning |
|---|---|---|
| 500 mW, 40 m/s | 780 m | 19.5 s |
| 500 mW, 30 m/s | 687 m | 22.9 s |
| 500 mW, 20 m/s | 592 m | 29.6 s |
| 10 dB stronger, 40 m/s | 1448 m | 36.2 s |
| 10 dB weaker, 40 m/s | 296 m | 7.4 s |
| 500 mW, 40 m/s, 2 dB fading | 800 m | 20.0 s |

- With 30% or 50% duty Wi-Fi around the wearer the 40 m/s warning is 18.9 s.
- A digital-style dive: 16.9 s at 80% duty, missed at 70% and below.
- A dive with one broken window every 2 s: 19.3 s; one in 4 is missed.
- **The 16 s target is exceeded in simulation. This does not show the device meets it:** margins were tuned on simulated wobble and the signal model is unmeasured.
- Regression guards are set in the scenario files; they are not the design target.

### US-2 Don't alarm me for ambient Wi-Fi
- Given bursty traffic (duty cycle 5, 20, 50, 90%) at any level up to saturation
- Then 0 ALERTs in each synthetic scenario
- On replayed ambient recordings: <= 1 false ALERT per hour (Phase 5 target) [validated only once recordings exist]
- Known limits, stated not hidden (all simulation):
  - traffic above 95% duty looks like video (97% duty at -10 dBm alerts)
  - a source about 80% busy or more that rises, such as walking toward a router in a long download, alerts (26 s in ALERT)
  - a source switching on looks like a rise
  - slow 1-2 dB wobble gives 2-6 false alarms per hour, above the target
  - **walking in a city is unsolved:** simulated rates ran from 0 to over 50 alarms per hour depending on assumed source numbers. Measure before redesigning.
  - a digital drone link below about 80% duty is missed; real duty cycles are unknown (TESTING.md Phase 2.4)

### US-3 Don't alarm me when I turn or walk
- Given a fixed source and a wearer who turns, walks or runs
- Then an alert explained by that motion is at most tier 1, with no beeping
- Built: turn rule and walking rule (Sprint 8). Not built: matching the front/back swap to the turn, and discounting step-rhythm jitter.
- Simulated: turning near a camera 4.7 s of beeping -> 0; walking up to one 25.5 -> 0.7 s; 30 min wandering between two cameras 183 -> 88 s.

### US-4 Still warn me if the drone shows up while I'm turning or walking
- Motion may lower urgency but never silences; an alert already sounding is never lowered
- Simulated, 500 mW dive, first beep before arrival: standing 19 s; looking around or spinning 19 s; just after a turn 13 s; **while walking 5 s** (gentle buzz from about 19 s)
- A 10 dB weaker drone while walking beeps only about 3 s before arrival

### US-5 Tell me the difference between a threat and a broken sensor
- Given a sector output stuck near 0, railed, or with no noise for 5 consecutive windows (0.5 s)
- Then that sector goes DEGRADED, three short chirps sound (not a threat pattern) and repeat every 10 min
- And the other sector and the IMU keep running; a DEGRADED sector never contributes to an ALERT
- And it recovers automatically after 2 s of normal readings
- Both sectors DEGRADED: state DEGRADED, no ALERT possible

### US-6 Alerts I notice and can't mistake
- Alert is non-directional (one pattern whatever the sector)

| Tier | Output | Meaning |
|---|---|---|
| 1 | rhythmic buzz | strong but not approaching, or explained by my motion |
| 2 | constant buzz, slow beep | approaching |
| 3 | constant buzz, fast beep | approaching fast |
| fault | three short beeps | a sensor is broken |

- Up at once; down only after 3 s
- No "all clear" cue: silence

### US-7 Never silently lose data
- Over >= 60 s continuous run: 0 lost blocks
- A lost block is counted and its window marked unusable, so it never counts toward the confirm window
- Built: lost DMA blocks and ADC overflows counted and written to the flash log hourly. No ring buffer or sequence numbers.

### US-8 Keep working if the IMU fails
- Given 3 bad reads in a row (failed or frozen) or no IMU at boot
- Then reset-and-retry; after 5 s: fusion off, radio only, confirm window doubled (6 s), fault chirp, no hang
- US-4 still holds: simulated first beep about 16 s before arrival with no IMU
- Limit: random garbage values are not recognized as a fault

### US-9 Keep up with the samples
- Compute per 10 ms block < 10 ms with >= 2x margin (target on-device: < 5 ms) [not measured]
- Battery runtime is out of scope: the prototype is powered externally (2026-11-26)

### US-13 Don't keep alarming me about a source that was already there
Decision 2026-11-25 (replaces learning sources away).
- A strong signal that is not rising buzzes gently for 10 s, then is silent
- A signal that rose and then holds buzzes for 30 s, then is silent
- Silenced means silent until it gets 3 dB stronger, or goes away
- Known limits: a hovering drone goes silent like a camera; a camera switching on nearby beeps briefly first

## Tuner (me, fitting thresholds)

### US-10 Record and replay any run
- The Pico prints one text line per window; `replay` on the same lines produces the same states
- Built for the soak: a checksummed log in flash (every event and hourly status; full records while walking and around alerts, about 54 minutes), readable over USB
- Not built: exact replay from the flash log (records have gaps, and the IMU is not recorded)

### US-11 Calibration and thresholds in one place
- Constants are in `core/config.h`; changing them needs no other edit
- Initial values are datasheet estimates (`P = V/0.0309 - 74.7`) and guesses, labeled as such

### US-12 Know whether a sensor board is alive
- Built: sending `m` over USB shows each sector's voltage, level and health once a second; a dead board is also reported as DEGRADED with its reason

## Open questions
- Does the chosen power source stay on at low current, and while its own charger is plugged or unplugged?
- Is 54 minutes of full records enough for the town outing and the alerts at home?
- Confirm the suggested defaults: tier 3 at 0.8 dB/s, walking limit 1.0 dB/s, no "all clear" cue
- City walking: decide after real recordings
