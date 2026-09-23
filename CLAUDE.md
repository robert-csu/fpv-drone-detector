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
the same detection logic, but they are **not** expected to hit the same
detection range. The Pi 4 should outperform the Pico W: it has a larger
power budget (bigger battery, headroom for stronger LNAs) and is carried
external to the body (backpack/purse, not a pocket), leaving room for a
larger-aperture antenna and avoiding body-worn RF attenuation. The Pico W's
pocket carry means a smaller antenna, tighter power budget, and body
attenuation on top of its lighter compute — so it should be treated as the
harder case for hitting the 800m/20s target, not an equal-performance
sibling of the Pi 4.

## Design target: 20 seconds minimum warning

Sized against combat FPV drone attack-dive speed (~90mph / 40m/s worst case,
not cruise speed), which requires roughly **800m detection range** as the
baseline. This is the number driving every hardware choice below — a
lower-power/shorter-range build would need to be re-derived from this same
math if the threat model changes.

## Detection architecture

Two physically distinct sensor types are used, and they are required to
genuinely cooperate rather than just sit side by side: the 5.8GHz array
senses the drone's own video downlink, the 915MHz module senses the pilot's
control uplink, and a fusion rule (below) combines their outputs into one
confidence-scored alert instead of treating them as two independent alarms.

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
- Detector choice: a **broadband RF power/log-detector IC** rather than a
  channelized analog-video receiver (e.g. RX5808). RX5808-style receivers
  only reliably demodulate old analog FM FPV video; modern combat drones
  increasingly use digital/OFDM video links (DJI O3, Walksnail-class) that
  a channel-locked analog receiver may not detect. A broadband energy
  detector is modulation-agnostic and covers both. Sourced: Analog Devices
  LTC5582 (order as LTC5582IDD#PBF), true-RMS responding, 49dB dynamic
  range and 0.2dB measured accuracy on 12dB-PAR OFDM at 5.8GHz specifically,
  41.6mA typ (lowest of four candidates evaluated), $16.35/unit — picked
  over AD8318 (better temp stability/dynamic range but no OFDM validation
  and highest current), ADL5902 (best dynamic range but no 5.8GHz OFDM
  data), and ADL5906 (eliminated — real datasheet showed −2.4 to −3.6dB
  temp drift at 5.8GHz despite its "higher dynamic range" marketing). See
  PARTS.md for the full comparison.
- LNA ahead of each detector adds ~15-20dB of link-budget margin — the
  single highest-value addition for reaching the 800m target with realistic
  obstruction/foliage losses factored in (idealized free-space math alone
  puts 800-900m within reach only at combat-typical boosted TX power
  (~500mW) with zero margin). Sourced for the prototype: Qorvo QPL9503
  (order as QPL9503TR7), 21.6dB gain typ. at 5.5GHz, 0.9dB NF, 56mA typ,
  2x2mm DFN, $5.52/unit — picked over the pricier/better-documented
  HMC717ALP3E alternative (guaranteed full-band spec, more compression
  headroom) since a prototype doesn't need the more conservative part; see
  PARTS.md for the full trade-off and the flagged upgrade path if bench
  testing shows QPL9503 saturating on ambient Wi-Fi or close-range targets.
- Per-antenna signal strength also gives **coarse bearing to the threat**
  (front vs. back), not just presence. This bearing data is not currently
  used for directional alerting (see Alerting below) — alerts are a single
  non-directional beep/haptic regardless of which antenna triggered — but
  the 2-antenna array still buys front/back coverage either way.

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
  pocket enclosure — sourced: Taoglas DCP.5900.12.4.A.02, RHCP, 12x12x4mm
  pin-fed ceramic chip patch, measured return loss well-matched ~5.68-6.0GHz+
  (see PARTS.md — its "DSRC 5850-5925MHz" product name undersells its actual
  measured bandwidth). Needs a 70x70mm centered ground plane for rated
  performance and a defined keepout, both real PCB layout constraints, not
  just a drop-in mechanical part. RHCP polarization was checked against FPV
  community convention (RHCP is standard for ~90% of circularly-polarized
  FPV gear; LHCP is a niche choice) and found to be the better bet across
  the realistic threat population, not just an accepted risk — see PARTS.md
  for the full analysis and the linear-polarized fallback candidate.

### 915MHz control uplink (second sensor — cooperates with 5.8GHz, see fusion rule below)

- Single omnidirectional antenna (CC1101 or RFM69HCW module, RSSI-based).
- Indicates proximity to the **pilot's controller**, not the drone directly
  — the drone can be physically closer or farther than its pilot. Useful as
  a corroborating cue, not the primary distance estimate.
- Directional sectoring isn't practical at this wavelength in a
  pocket/backpack-sized device (patch antennas would be much larger than at
  5.8GHz), so this stays a single omni antenna at shorter effective range
  (~100-200m class, not the 800m target).

### Two-sensor fusion (cooperation, not just redundancy)

The 5.8GHz and 915MHz sensors are physically distinct (different frequency,
antennas, and RX chains) and sense different emitters (drone vs. pilot
controller), so agreement between them is much stronger evidence than either
alone. Fusion rule:

- **5.8GHz alone crosses threshold** → baseline-severity alert. This is the
  primary trigger and must work standalone, since the drone can be in range
  while the pilot (and their controller) is much farther away.
- **5.8GHz and 915MHz both cross threshold within a shared time window** →
  escalate confidence/severity (louder beep, stronger haptic). Two
  independent RF emissions agreeing is the mitigation for the open item
  below on rejecting ambient 5.8GHz noise (e.g. Wi-Fi) at long range, where
  5.8GHz SNR alone is too low to trust — exact time-window and threshold
  values are not yet tuned.
- **915MHz alone crosses threshold, 5.8GHz does not** → low-confidence
  advisory only (pilot/controller nearby, drone itself not yet in 5.8GHz
  range or outside line-of-sight). Never suppresses a 5.8GHz-only alert, and
  is never treated as equivalent to a direct drone detection.

### Pico W hardware note

3 native ADC-capable pins (GPIO26-28) are enough for 2 sectors — no external
ADC needed (this was a blocker at 4 sectors, not at 2).

### Pico W power

Sourced: Adafruit 3.7V 1200mAh LiPo battery (JST-PH, built-in protection)
+ Adafruit Micro-Lipo v2 USB-C charger (MCP73831-based) — see PARTS.md for
full specs/prices. The Pico's onboard RT6150B buck-boost regulator accepts
1.8-5.5V on VSYS directly from the raw battery, no separate boost converter
needed, and the official board's VBUS/VSYS isolation diode makes it safe to
run off the battery while also charging via USB-C.

**Real constraint found while sizing this: the RF chain (2x LNA + 2x
detector + 915MHz module) cannot be powered from the Pico's `3V3(OUT)` pin**
— that pin is capped at 300mA shared with the RP2040's own draw, and the RF
chain draws ~212mA (2x QPL9503 LNA at 56mA + 2x LTC5582 detector at 41.6mA
+ ~17mA 915MHz RX), plus ~70mA for the Pico core itself, for ~282mA total.
The RF chain needs its own regulation tapped directly off VSYS/the battery
rail, not the Pico's 3.3V output. Estimated runtime on the 1200mAh cell:
~4.3h.

### Pico W PCB assembly plan

The 5.8GHz LNA (QPL9503) and detector (LTC5582) are both leadless
(DFN) packages — not hand-solderable, so the per-sector RX board goes
through a PCBA (fab + assembly) service like JLCPCB or PCBWay rather than
being hand-built.

- Deliverables to the fab house: Gerbers, BOM, and a pick-and-place file
  from the PCB CAD tool (KiCad).
- **Expect the QPL9503 and LTC5582 to need consigned sourcing** — niche RF
  parts like these are unlikely to be in JLCPCB/PCBWay's stocked parts
  library, unlike common passives/ICs. Plan to order them directly from
  DigiKey/Mouser and ship them to the fab house ahead of the PCBA order,
  rather than assuming the service can source them itself.
- Timeline: the advertised "24-48hr assembly + 2-7 day shipping" (~7-10
  business days total) only applies to boards built entirely from a fab
  house's in-stock library. With consigned RF parts, budget **2-3 weeks**
  end-to-end (ordering parts → shipping them to the fab house → assembly →
  shipping the finished board back), not the optimistic case.

## Alerting

- Audible beep (piezo buzzer, PWM-driven).
- Haptic buzz (ERM/LRA vibration motor, PWM via transistor), intensity/
  frequency increasing with the fused confidence/severity from the
  two-sensor fusion rule above (proximity proxy), not raw 5.8GHz strength
  alone.
- Alerts are non-directional (single beep/haptic, not per-antenna). Directional
  alerting was considered — the per-antenna bearing data would support it —
  but is not currently being implemented.

## Open items / not yet decided

- Confirm front/back is the right placement for the 2 antennas (vs.
  left/right or some other split) — depends on enclosure/carry orientation,
  not yet finalized.
- Whether to run just 2 sectors on the Pi 4 too, or add more there since it
  has more room/power than the Pico W (current plan: keep both devices on
  the same 2-antenna design so detection logic stays portable).
- Detailed detection logic beyond raw threshold (e.g. rejecting ambient
  Wi-Fi noise in the 5.8GHz band at long range, where SNR is low) — the
  two-sensor fusion rule is the intended mitigation, but its time window
  and thresholds aren't tuned yet, so the range estimates above aren't
  trustworthy in real environments until that's validated, not just
  free-space math.
- The Pico W's 5.8GHz RX chain (patch antenna, LNA, detector IC) is now
  fully sourced (see PARTS.md) — remaining hardware gaps are the Pi 4's
  antennas/battery (specs assumed but not sourced to real part numbers),
  the 915MHz transceiver module (CC1101 vs. RFM69HCW undecided), the
  piezo buzzer and haptic motor, enclosures for both devices, and an
  external ADC for the Pi 4 (which, unlike the Pico W, has no native
  analog input pins to read the detector ICs' output).
