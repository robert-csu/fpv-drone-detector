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
  it. The course handout lists only 40-pin Linux Pis as platforms; using the
  Pico W was OK'd verbally in class — the instructor said "any Raspberry
Pi" (not yet confirmed in writing for the Pico specifically). The
  Linux-only menu mechanisms (kernel driver, SCHED_FIFO, etc.) still need a
  home on the Pi 4.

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

Two cooperating sensors (course requirement §3.1: two physically distinct
sensors fused into one decision): the 5.8GHz array, which senses the drone's
own video downlink, and an IMU on the wearer (see "IMU" below), which tells
the detector whether an RF change came from the drone or from the wearer's
own motion. The beeper/haptic motor are actuators, not sensors, and don't
count toward this. A 915MHz control-uplink sensor was previously planned and has
been **dropped** — it only senses the pilot's controller (which can be far
from the drone, ~100-200m effective range vs. the 800m target), so it added
cost, power, and board complexity for a corroborating cue rather than a
direct drone detection. The downlink is the signal that matters.

### 5.8GHz video downlink (sole detection signal — emitted by the drone itself)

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
- LNA ahead of each detector, followed by a 5.8GHz bandpass filter
  (Mini-Circuits BFCN-5750+). **Correction from the datasheet-level link
  budget (RF_BOARD.md "Range reality check"):** the LNA does *not* add
  15-20dB of margin as previously assumed. A 500mW drone at 800m in free
  space arrives at the detector at ≈ −52dBm, right on the LTC5582's
  effective floor (0dB margin). The limit is detector sensitivity, not LNA
  noise. Decision: build v1 with a single LNA, measure real range, and add
  a second LNA stage (or a balun input) in v2 only if testing confirms the
  shortfall. Sourced for the prototype: Qorvo QPL9503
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

- **Pi 4**: 5.8GHz patch, 6-8dBi, RP-SMA male (matches the gain range
  assumed above). Confirmed good fit for the design.
- **Pico W**: 5.8GHz: a **compact rigid patch (6-9dBi)** is required here, not a flex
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
  measured bandwidth). Needs a centered ground plane and a defined keepout,
  both real PCB layout constraints, not just a drop-in mechanical part.
  Taoglas rates it on 70x70mm, but its datasheet (p.20) also measures
  50x50mm and 100x100mm: return loss and efficiency are near-identical
  across 5650-5850MHz, so the RF board was shrunk to 50x50mm. Gain/pattern
  is only published for 70x70; a smaller plane may cost a few tenths of a
  dB of peak gain (estimate, unmeasured) — confirm in range testing. RHCP polarization was checked against FPV
  community convention (RHCP is standard for ~90% of circularly-polarized
  FPV gear; LHCP is a niche choice) and found to be the better bet across
  the realistic threat population, not just an accepted risk — see PARTS.md
  for the full analysis and the linear-polarized fallback candidate.

### Ambient 5.8GHz rejection

With the 915MHz sensor dropped, there is no second independent emission to
corroborate a weak 5.8GHz reading, so rejecting ambient 5.8GHz Wi-Fi at long
range (low SNR) has to come from the 5.8GHz signal itself. Not yet designed
— candidate cues: FPV video is a continuous transmission while Wi-Fi is
bursty/duty-cycled, an approaching drone shows a steadily rising power
trend, and the front/back power ratio from the 2 sectors — plus IMU fusion
(below). See Open items.

### IMU (second sensor — wearer motion)

Sourced: HiLetgo GY-521 MPU-6050 breakout (accel + gyro, I2C, hardware
FIFO) — a separate off-the-shelf board wired to the Pico W / Pi 4, entirely
independent of the custom RF PCB. See PARTS.md. How it cooperates with RF:

- **Fixed source vs. drone:** when the wearer turns, a fixed Wi-Fi source's
  power swaps between front/back sectors in step with the gyro-measured turn;
  a drone's power rises independently of the wearer's motion.
- **Step/sway rejection:** accelerometer-detected steps explain RF power
  jitter, so it isn't mistaken for a rising-power (approach) trend.
- **Relative bearing:** gyro yaw turns front/back into "relative to where I
  was facing N seconds ago". No magnetometer, so yaw drifts over minutes —
  no absolute (compass) bearing. Acceptable since alerts are
  non-directional; a separate magnetometer board can be added on the same
  I2C bus later if absolute heading is needed.

Wiring: VCC to 3.3V (not 5V, keeps I2C at 3.3V), I2C on Pico GPIO4/5
(I2C0) or Pi 4 GPIO2/3 (pins 3/5).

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
detector) should not be powered from the Pico's `3V3(OUT)` pin** — that pin
is capped at 300mA shared with the RP2040's own draw, and the RF chain draws
~195mA (2x QPL9503 LNA at 56mA + 2x LTC5582 detector at 41.6mA), plus ~70mA
for the Pico core itself, for ~265mA total — under the cap on paper but with
almost no margin, and the LNAs/detectors are better off on a clean, quiet
rail anyway. The RF chain needs its own regulator (on the custom RF PCB),
tapped directly off VSYS/the battery rail. Estimated runtime on the 1200mAh
cell: ~4.5h.

### Pico W custom RF PCB

The 5.8GHz RX chain (LNA + detector, per sector) goes on a **custom PCB
designed in KiCad**, with the Gerbers sent to a fab house. The LNA
(QPL9503) and detector (LTC5582) are both leadless (DFN) packages — not
hand-solderable, so the board goes through a PCBA (fab + assembly) service
like JLCPCB or PCBWay rather than being hand-built.

- **One board per sector, each carrying its own patch antenna + LNA +
  detector** (+ RF-rail regulator) — the fab house sources and fits the
  Taoglas patch too, not just the LNA/detector. Keeping the patch on the
  same board feeds the LNA over a short trace instead of a connector/cable,
  so no pre-LNA loss eats into the link budget. Two identical boards (plus
  a spare), mounted back-to-back in the enclosure for front/back coverage.
- Board is 50x50mm, patch centered (see the ground-plane note under Antenna
  selections); keep the LNA/detector/regulator out of the patch keepout (or
  on the back side under the ground plane) per the Taoglas layout guide.
- The patch is pin-fed (feed pin through the board), so the PCBA order
  needs through-hole assembly, not just SMT — confirm the fab house offers
  it (JLCPCB and PCBWay both do, as a separate line item).

- Deliverables to the fab house: Gerbers, BOM, and a pick-and-place file
  from the PCB CAD tool (KiCad). The boards are ordered as a **2×2 tray**
  built in KiCad (`hardware/rf-sector-panel/`, generated from the single
  board by `panelize.py`; fab outputs in `hardware/rf-sector/fab/panel/`),
  ordered as *Panel by Customer*, not via JLC's own panelizer.
- **Have the fab house source the QPL9503 and LTC5582 with the PCBA
  order** rather than buying them separately and shipping them overseas
  (international shipping, customs, and handling risk for no real gain).
  QPL9503 is sold by LCSC (JLCPCB's sister company) so may be in the
  stocked library directly; LTC5582 likely isn't, but JLCPCB's global
  sourcing / PCBWay's turnkey service can buy it from DigiKey/Mouser on
  our behalf (adds markup and lead time). Confirm per part by uploading the
  BOM to the fab house's quote tool. Consigning (buying and shipping parts
  ourselves) is the fallback only if a part comes back unsourceable.
  Include 1-2 spares of each in the order for assembly attrition.
- Timeline: the advertised "24-48hr assembly + 2-7 day shipping" (~7-10
  business days total) only applies to boards built entirely from a fab
  house's in-stock library. With a globally-sourced part, budget roughly
  **2-3 weeks** end-to-end (part procurement → assembly → shipping the
  finished board back), not the optimistic case.

## Alerting

- Audible beep: 12085 passive magnetic buzzer (42Ω), PWM tone (~2-2.7kHz)
  via an NPN transistor driver — too much current (~80mA) for a GPIO.
- Haptic buzz: VAKTOK 10mm coin ERM vibration motor, PWM via transistor,
  intensity/frequency increasing with detection confidence/severity from
  the 5.8GHz signal (proximity proxy).
- Both loads run off VSYS/battery (Pico) or 5V (Pi 4), not `3V3(OUT)`. See
  PARTS.md for the driver circuit and rejected alternatives.
- Pico W build: the breadboard is bring-up only. The final pocket build is
  one soldered **perfboard carrier** (both drivers + IMU header + battery
  and RF-board connectors; the Pico sits beside it on female-female
  jumpers), not a custom PCB. A KiCad
  carrier is a possible v2. Layout: CARRIER_BOARD.md.
- Alerts are non-directional (single beep/haptic, not per-antenna). Directional
  alerting was considered — the per-antenna bearing data would support it —
  but is not currently being implemented.

## Open items / not yet decided

- RF sector board design review: blockers B1–B3 and should-fix S1–S3/S6
  were fixed on 2026-10-13 (DRC/ERC clean). Still open before ordering:
  the order-time items (POFV filled/capped vias for S4, the JLC04161H-7628
  stackup with impedance control for S1, panelization P1) and the BOM
  part numbers that are still blank — see `hardware/rf-sector/REVIEW_ISSUES.md`.

- Confirm front/back is the right placement for the 2 antennas (vs.
  left/right or some other split) — depends on enclosure/carry orientation,
  not yet finalized.
- Whether to run just 2 sectors on the Pi 4 too, or add more there since it
  has more room/power than the Pico W (current plan: keep both devices on
  the same 2-antenna design so detection logic stays portable).
- Detailed detection logic beyond raw threshold (e.g. rejecting ambient
  Wi-Fi noise in the 5.8GHz band at long range, where SNR is low). This
  was previously going to be mitigated by 915MHz/5.8GHz fusion; with the
  915MHz sensor dropped it must come from the 5.8GHz signal alone (see
  Ambient 5.8GHz rejection) and is not yet designed, so the range
  estimates above aren't trustworthy in real environments until that's
  validated, not just free-space math.
- The Pico W's 5.8GHz RX chain (patch antenna, LNA, detector IC) is now
  fully sourced (see PARTS.md) — remaining hardware gaps are the Pi 4's
  antennas/battery (specs assumed but not sourced to real part numbers),
  the RF-rail regulator for the custom RF PCB, the alert driver transistors/diodes, enclosures for both devices, and an
  external ADC for the Pi 4 (which, unlike the Pico W, has no native
  analog input pins to read the detector ICs' output).
