# FPV Drone Detector

CS370 term project: an early-warning detector for FPV drones, sized to give a
civilian enough time to find shelter from an approaching attack drone (combat
FPV / loitering-munition threat model, e.g. Shahed-style and FPV kamikaze
drones). This is a passive RF *detector* only — it senses drone emissions and
alerts the user; it has no jamming, spoofing, or interference capability.

Status: hardware architecture decided, no code written yet. Nothing below has
been physically built/tested — figures are link-budget estimates and need
validation once hardware is in hand.

## Two prototypes

- **Raspberry Pi 4** — larger form factor, carried in a backpack/purse. More
  CPU/power headroom, so it can run heavier signal processing.
- **Raspberry Pi Pico W** — pocket-sized. Same sensing hardware and detection
  concept as the Pi 4, but constrained to lightweight processing (no SDR-style
  DSP). Onboard 2.4GHz Wi-Fi/BT radio is unrelated to detection and unused for
  it.

Both devices share the same sensing architecture and, as much as possible,
the same detection logic — they differ mainly in compute budget.

## Design target: 20 seconds minimum warning

Sized against combat FPV drone attack-dive speed (~90mph / 40m/s worst case,
not cruise speed), which requires roughly **800m detection range** as the
baseline. This is the number driving every hardware choice below — a
lower-power/shorter-range build would need to be re-derived from this same
math if the threat model changes.

## Detection architecture

### 5.8GHz video downlink (primary proximity signal — emitted by the drone itself)

- 2x patch antenna array, placed ~180° apart (front/back), not 4 — reduces
  cost/complexity but trades away full gapless 360° coverage. With only 2
  antennas, closing the ring means using wider-beamwidth, lower-gain patches
  (~120-150° beamwidth each instead of the ~60-70° a high-gain patch would
  give) to minimize the blind spots on the left/right sides — those gaps
  don't fully disappear, just shrink. This is a known, documented limitation:
  a drone approaching from directly to the side is the weak point of this
  layout. **Antenna placement (front/back vs. some other split) is an
  assumption — confirm/adjust once the enclosure/carry orientation is
  decided.**
- Each antenna has its **own parallel RX chain** (LNA + broadband RF
  log-power detector), not a single switched chain — avoids switch insertion
  loss and blind spots from switching. Roughly $10-25/sector in parts.
- Detector choice: a **broadband RF power/log-detector IC** (e.g.
  AD8318-class) rather than a channelized analog-video receiver (e.g.
  RX5808). RX5808-style receivers only reliably demodulate old analog FM FPV
  video; modern combat drones increasingly use digital/OFDM video links
  (DJI O3, Walksnail-class) that a channel-locked analog receiver may not
  detect. A broadband energy detector is modulation-agnostic and covers both.
- LNA ahead of each detector adds ~15-20dB of link-budget margin — the
  single highest-value addition for reaching the 800m target with realistic
  obstruction/foliage losses factored in (idealized free-space math alone
  puts 800-900m within reach only at combat-typical boosted TX power
  (~500mW) with zero margin).
- Per-antenna signal strength also gives **coarse bearing to the threat**
  (front vs. back), not just presence — this should drive directional
  alerting (see below), since knowing which way to move matters for "find
  shelter." With only 2 antennas this is front/back resolution only, not
  quadrant-level.

### Antenna selections

- **Pi 4**: 915MHz quarter-wave whip, 3dBi, SMA male, ~82mm (omni — matches
  the 915MHz section below); 5.8GHz patch, 6-8dBi, RP-SMA male (matches the
  gain range assumed above). Both confirmed good fits for the design.
- **Pico W**: 915MHz helical spring, ~18mm, solder-mount (omni — matches).
  5.8GHz: a **compact rigid patch (6-9dBi)** is required here, not a flex
  FPC antenna — a 2-3dBi flexible FPC antenna (u.FL, ~22×11mm) was initially
  recommended for this slot and was rejected: at ~5dB less gain than a
  patch, it would cut the Pico's effective range to roughly 450-500m
  (~11-12s of warning at 40m/s dive speed), missing the 20s/800m target,
  and flex FPC antennas are typically quasi-omnidirectional rather than
  having a defined beamwidth, which would also break the front/back bearing
  feature. Patches can be small enough (~15-25mm square) to still fit the
  pocket enclosure — exact part not yet sourced.

### 915MHz control uplink (secondary/corroborating signal)

- Single omnidirectional antenna (CC1101 or RFM69HCW module, RSSI-based).
- Indicates proximity to the **pilot's controller**, not the drone directly
  — the drone can be physically closer or farther than its pilot. Useful as
  a corroborating cue, not the primary distance estimate.
- Directional sectoring isn't practical at this wavelength in a
  pocket/backpack-sized device (patch antennas would be much larger than at
  5.8GHz), so this stays a single omni antenna at shorter effective range
  (~100-200m class, not the 800m target).

### Pico W hardware note

3 native ADC-capable pins (GPIO26-28) are enough for 2 sectors — no external
ADC needed (this was a blocker at 4 sectors, not at 2).

## Alerting

- Audible beep (piezo buzzer, PWM-driven).
- Haptic buzz (ERM/LRA vibration motor, PWM via transistor), intensity/
  frequency increasing as detected signal strength increases (proximity
  proxy).
- Directional alerting (e.g. per-antenna haptic motors or LEDs) is enabled by
  the 2-antenna array and should be treated as a real feature, not a stretch
  goal, since it's the difference between "a drone is near" and "run that
  way" — the latter is what the 20s target is actually for. Resolution is
  front/back only with 2 antennas.

## Open items / not yet decided

- Confirm front/back is the right placement for the 2 antennas (vs.
  left/right or some other split) — depends on enclosure/carry orientation,
  not yet finalized.
- Whether to run just 2 sectors on the Pi 4 too, or add more there since it
  has more room/power than the Pico W (current plan: keep both devices on
  the same 2-antenna design so detection logic stays portable).
- Detailed detection logic beyond raw threshold (e.g. rejecting ambient
  Wi-Fi noise in the 5.8GHz band at long range, where SNR is low) — needed
  before the range estimates above are trustworthy in real environments,
  not just free-space math.
- Exact LNA/detector part numbers, and the Pico's replacement 5.8GHz patch —
  architecture is set, Pi 4 antennas are sourced, these are not yet.
