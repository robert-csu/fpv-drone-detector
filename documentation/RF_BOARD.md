# 5.8GHz Sector RX Board — Design Draft

One board per sector (2 per device + 1 spare). Each board: patch antenna →
LNA → bandpass filter → RMS detector → analog DC out to the Pico ADC.
Designed in KiCad, fabbed + assembled (PCBA) by JLCPCB/PCBWay.

Status: **draft.** Antenna, LNA, detector, and regulator sections are from
their datasheets (Taoglas SPE-15-8-071 Rev G, QPL9503 Rev G, LTC5582 Rev D,
TPS7A20). The bandpass filter is still a placeholder: two candidates are
named, datasheets not yet read.

## Board architecture (set by the antenna)

- **Top side = antenna side.** Top copper is one solid 50×50mm ground
  plane with the patch at its exact center, and **nothing else on top**:
  no parts, no traces, no silkscreen-heavy logos near the patch. Taoglas
  says a square, symmetric ground plane and a symmetric environment are
  critical to the circular polarization (axial ratio). Off-center
  placement detunes it badly: their edge-mounted test moves the match
  above 5.9GHz (datasheet §10.1).
- **Bottom side = all electronics.** The patch's feed pin passes through
  the board and is soldered on the bottom, where the RF trace starts. So
  the LNA sits on the bottom right next to the feed pin, and the
  patch→LNA path is a few mm of trace with no connector or cable.
- **Assembly:** single-sided SMT on the bottom, plus one pin-fed part on
  top (the patch). The fab reflows the bottom, then fits the patch from
  the top with its double-sided adhesive pad and solders the pin on the
  bottom (through-hole/hand-solder service).
- **Two boards mount back-to-back**, bottoms (electronics) facing each
  other and patches facing outward front and back. Each board's ground
  plane also shields the other board's electronics.

## Signal chain

```
Taoglas patch ──(short 50Ω, <5mm)──► QPL9503 LNA ──► 5.8GHz BPF ──► LTC5582 ──► OUT ──► connector ──► Pico GPIO26/27 (ADC)
                                        ▲                              ▲
VSYS/battery ──► 3.3V LDO ──────────────┴──────────────────────────────┘
```

## Connector (board → Pico), 4-pin

| Pin | Net | Notes |
|---|---|---|
| 1 | VBAT | Raw LiPo / VSYS rail, 3.0-4.2V, ~100mA per board |
| 2 | GND | |
| 3 | DET_OUT | LTC5582 OUT, ~0.69V idle → ~2.4V max; fits Pico 0-3.3V ADC directly |
| 4 | GND | Second ground beside the analog signal |

Footprint: JST-SH or JST-PH 4-pin, whichever is in the fab's parts library.
Pick at layout time.

## Antenna — Taoglas DCP.5900.12.4.A.02

- 12×12×4mm ceramic patch, RHCP, 50Ω, single feed pin (0.85mm dia, 2.4mm
  long). Mounted by the pin plus a double-sided adhesive pad on its base.
- Measured on its 70×70mm reference ground plane: return loss better than
  −10dB from ~5680MHz to 6000MHz (~−17dB at 5800MHz), efficiency ~80-90%
  and peak gain ~6dBi across 5600-6000MHz. The table's "5.1dBi" is quoted
  for the DSRC band only. Use **~6dBi** for 5.8GHz link budgets.
- **Footprint** (datasheet §6; dimensions read off the drawing as
  diameters, confirm when drawing the KiCad footprint):
  - Plated through-hole, 1.0mm drill, for the feed pin.
  - Top: 3mm keepout (ground-plane clearance) around the hole.
  - Bottom: 2.5mm solder pad, 3.5mm keepout in the bottom copper, with
    the 50Ω trace leaving the pad.
  - Inner layers: clear the planes around the pin too (≈3.5mm). Taoglas's
    reference board is a single brass plate so they don't specify this;
    it's my inference for a 4-layer board.
- 1.6mm board + 2.4mm pin leaves ~0.8mm of pin below the board for the
  solder joint.
- **Size option for the pocket build:** Taoglas's §10.2-10.3 show return
  loss and efficiency nearly identical on a 50×50mm ground plane vs
  70×70mm. Radiation pattern and axial ratio at 50×50 aren't shown.
  **Decision (2026-10-11): the board is 50×50mm** so two fit the pocket
  enclosure; 70×70 remains Taoglas's datasheet baseline, and the few
  tenths of a dB of peak gain this may cost are unmeasured until range
  testing.

## Power — TI TPS7A2033PDBVR, one per board

- Each board makes its own 3.3V from VBAT, so both boards are identical and
  the RF parts get a quiet local supply, not one shared over a cable.
- Load: QPL9503 ~56mA (likely less at 3.3V, see below) + LTC5582 41.6mA
  ≈ **~100mA per board**.
- **TPS7A2033PDBVR**: fixed 3.3V, 300mA, SOT-23-5 (picked over the 1×1mm
  X2SON for an easier footprint and inspection). Pinout: 1 IN, 2 GND,
  3 EN, 4 NC, 5 OUT.
- 1.0µF ceramic on IN and on OUT, close to the pins (datasheet typical
  application).
- EN tied to IN (always on). EN has an internal ~500k pulldown, so don't
  leave it floating and expect "on".
- Noise ~6.7µVrms. Dropout is ~100mV or less at our ~100mA (datasheet
  plots), so 3.3V holds until the battery drops to ~3.4V, which covers
  nearly all of a LiPo's usable charge.
- LTC5582 absolute max VCC is 3.8V, so it **cannot** run off the raw LiPo
  (4.2V when full). The regulator is required, not optional.

## LNA — Qorvo QPL9503 (2×2mm DFN-8)

Pinout: 1 Vbias, 2 RF In, 3 NC, 4 GND, 5 Shut Down, 6 GND, 7 RF Out, 8 NC,
paddle = RF/DC GND. Ground the NC pads (datasheet asks for this).

Use the datasheet's 5-6GHz eval-board circuit (all 0402):

| Ref | Value | Placement |
|---|---|---|
| C1 | 10pF Hi-Q (GJM1555C1H100FB01D) | Series DC block, antenna → pin 2 |
| C8 | 0.2pF Hi-Q (GJM1555C1HR20BB01D) | Shunt to GND at pin 2 (input match) |
| L1 | 18nH wirewound (Coilcraft 0402CS-18NXGRW) | RF choke, 3.3V → pin 7 |
| C3 | 1000pF X7R | Bypass at L1's supply end |
| C4, C5 | 0.1µF X5R | Supply bypass (C4 at L1 node, C5 at R4 node) |
| R4 | 4.3k (**bench-tune**) | 3.3V → pin 1, sets bias current |
| C2 | 5.6pF C0G | Series DC block, pin 7 → filter |
| C9 | 0.4pF Hi-Q (GJM1555C1HR40BB01D) | Shunt to GND on the filter side of C2 (output match; datasheet p.3 eval schematic) |
| R2 | 220k | Pin 5 → GND (always on, FDD config). Eval board R1 (0Ω, pin 5 → external power-down control) is omitted: FDD = DNP, and pulling pin 5 high would shut the LNA down |

- **Supply-voltage caveat:** every QPL9503 spec, and the 4.3k R4 value, is
  at **VDD = 5V**. 3.3V is the bottom of its operating range (3.3-5.25V),
  and the datasheet gives no R4 value for 3.3V. Expect lower current, gain,
  and P1dB at 4.3k. Plan to measure IDD on the first board and lower R4
  toward ~56mA. Never go above the 90mA max.
- Match values (C8, C9) were tuned on Qorvo's Rogers 4003C eval board. On a
  FR4 fab stackup they may need re-tuning. Keep the footprints and treat the
  values as a starting point.
- Paddle: minimum 3 vias, 0.25mm finished hole (datasheet note 3). More is
  better.
- Gain at 5.8GHz from the datasheet plot: ~21dB.

## Bandpass filter — Mini-Circuits BFCN-5750+ (1206 LTCC)

**Required, not optional.** The QPL9503 has gain from 0.6 to 6GHz and the
LTC5582 responds from 40MHz to 10GHz. The detector reads *total* power, so
without a filter it reads the LNA's own amplified wideband noise plus every
2.4GHz Wi-Fi and cellular signal around. Place it **after** the LNA, never
before: loss before the LNA adds directly to the noise figure.

**Picked BFCN-5750+ over Johanson 5515BP15C725:**

| | BFCN-5750+ | 5515BP15C725 |
|---|---|---|
| Passband | 5650-5850 spec; ~2dB loss from 5550-5950 (typ. data) | 5150-5875 |
| Insertion loss | 1.85dB typ, 2.5 max | 2.5dB max (no typ. given) |
| Return loss in band | ~19-23dB | 9.5dB min |
| Rejection at 2.4GHz | ~43dB | ~38-40dB (plot), 30 min |
| Rejection at 5150-5350 (Wi-Fi UNII-1/2) | ~3-7dB | none, in passband |
| Package | 1206 (3.2×1.6mm), 4 pads | 0805 (2.0×1.25mm), 4 pads |
| Datasheet | Full typical data table, 2014 | 2-page spec, 2003 |

Deciding factor: FPV video channels run ~5645-5945MHz (bands A/B/E/F/R).
The BFCN covers all of that at ~2dB loss (2.03dB at 5950MHz typ). The
Johanson stops at 5875MHz, cutting off the top raceband/E-band channels,
and also passes 5150-5650MHz, which lets in lower-band Wi-Fi the drone
never uses.

- Pads: 1 = IN, 3 = OUT, 2 & 4 = GND.
- **No DC path through the filter is allowed** (datasheet note 2), so the
  DC blocks stay: C2 (LNA output side) and the 10pF series cap at the
  detector input.
- Land pattern: Mini-Circuits PL-305. It puts ground vias *in* the ground
  pads and says to plug them so solder doesn't wick away. Either order
  plugged/capped vias for those pads or put the vias just outside the
  pads.
- PL-305's trace widths are for Rogers RO4350B. Use our own 50Ω CPWG
  width from the fab calculator.

Note: 5.8GHz Wi-Fi (UNII-3, 5725-5850MHz) is inside this band, so no filter
can remove it. Rejecting it is a firmware job (see CLAUDE.md open items).

## Detector — Analog Devices LTC5582 (3×3mm DFN-10)

Pinout: 1 VCC, 2 IN+, 3 DEC, 4 IN−, 5 GND, 6 OUT, 7 RT2, 8 RT1, 9 EN,
10 FLTR, 11 (exposed pad) GND.

Single-ended input configuration (datasheet Fig. 1/3):

| Ref | Value | Placement |
|---|---|---|
| — | 10pF C0G (see note) | Series DC block, filter → IN+ (pin 2) |
| — | 91Ω | Across IN+ and IN− (broadband 50Ω termination) |
| — | 10pF C0G (see note) | IN− (pin 4) → GND (AC ground) |
| — | DNP footprints | π-match around IN+ for bench tuning |
| DEC | NC | Pin 3 floating is allowed |
| VCC | 1µF + 1nF | Bypass at pin 1, 1nF closest |
| R1 | 1.5Ω | Series in VCC feed (eval board) |
| EN | 0Ω (R22) to VCC | Always on. EN must never exceed VCC + 0.3V. Not a 100k pull-up: EN sinks 125–200µA, so 100k would leave it at ~0.7–1V, under the 1V V_IH (review B2) |
| RT1, RT2 | 0Ω to GND | Temperature compensation disabled |
| FLTR | **10nF to VCC** (see below) | Datasheet minimum is 8nF |
| OUT | 1nF to GND at pin, then to connector | 100Ω internal series R, ±5mA max |

- **Coupling-cap note:** the eval board uses 1nF everywhere because it
  covers 40MHz-10GHz. At 5.8GHz a 1nF 0402 is far above its self-resonance
  and behaves like an inductor. A ~10pF C0G is close to series-resonant at
  5.8GHz, so it makes a better DC block and AC ground for this design.
- **Input match:** single-ended S11 at 5800MHz is 0.377∠151° (24−j10Ω
  from datasheet Table 1), about 8.5dB return loss. That's usable as-is, and
  the DNP π-match footprints let it be improved on the bench.
- **FLTR cap sets the envelope bandwidth, a firmware decision.** The eval
  board uses 100nF, which smooths the output heavily. With ~10nF, fall time
  is ~5µs, so the Pico (500ksps ADC) can see individual Wi-Fi packets and
  the gaps between them. A continuous FPV video link has no gaps. That
  difference is the most promising Wi-Fi-rejection cue, so keep the filter
  fast and do the averaging in firmware.
- **Sensitivity at 5.8GHz:** the ±1dB linear range starts at −46dBm, and
  the no-signal output (0.69V) lines up with the log slope at about
  **−52dBm**: 0.69V = 30.9mV/dB × (P + 74.7). That's the detector's
  effective floor. Below it the output just sits at idle. See range note.

## Range reality check

Single-LNA chain, 500mW drone at 800m, free space, at the detector input:

| Stage | Level |
|---|---|
| At antenna port: 27dBm TX + 2dBi + 6dBi − 105.8dB path loss | −70.8dBm |
| After LNA (+21dB) | −49.8dBm |
| After BFCN-5750+ (−2dB) | **≈ −52dBm** |
| LNA noise after filter (−174 + 89 [~800MHz BW] + 1 NF + 21 − 2) | ≈ −65dBm |
| LTC5582 effective floor (above) | ≈ −52dBm |

So the limit isn't the LNA's noise, which sits 13dB below the signal. It's
the **detector's own floor**: the 800m signal lands right on it, with 0dB
margin before foliage, walls, body attenuation, or a lower-power drone
(25-200mW is common). CLAUDE.md's "LNA adds ~15-20dB of margin" doesn't
hold. The LNA is what gets the signal to the floor at all.

**Decision (v1 board): single LNA, test first.** Build the single-LNA chain,
measure real detection range on the bench and in the field, and add gain in a
v2 board only if testing confirms the shortfall. Options for v2, in order of
preference:

- **Second LNA stage** (another QPL9503 after the filter): the signal goes
  to ≈ −31dBm and the first LNA's noise to ≈ −44dBm, both well above the
  detector floor. The chain is then limited by the LNA's noise (the
  correct place to be), with ~13dB of free-space margin at 800m. Cost:
  +56mA per board (~+112mA per device, runtime ~4.5h → ~3.2h), and strong
  close signals push the detector past +3dBm. That's fine for a "very
  close" alarm, and still under its +18dBm absolute max until a drone is a
  few meters away.
- 1:8 balun / LC match into the LTC5582 differential input: datasheet says
  ~9dB better sensitivity than single-ended. Less gain than a second LNA,
  no extra current, but a fussy match to get right at 5.8GHz.

## Layout rules

- **Stackup (4-layer, 1.6mm): JLCPCB JLC04161H-7628**, entered in Board
  Setup → Physical Stackup: 0.035mm outer copper, 0.2104mm 7628 prepreg
  (εr 4.4), 0.0152mm inner copper, 1.065mm core (εr 4.43). The 0.35mm /
  0.3mm-gap coplanar line is ~50Ω on this stackup; it would be ~34Ω on
  the 0.1mm-prepreg JLC04161H-3313, so order exactly this stackup with
  impedance control.
  - L1 (top): solid GND = antenna ground plane. Only the patch keepout
    is cut out.
  - L2: GND, plus power routing kept away from the RF path if needed.
  - L3: solid GND. This is the reference plane for the bottom RF traces.
  - L4 (bottom): all components, RF traces, signal routing.
- 50Ω lines on L4 as grounded coplanar waveguide referenced to L3. Size
  them with the fab's impedance calculator for their stackup and order
  with impedance control.
- RF traces as short as possible, especially patch → LNA (every 0.1dB lost
  before the LNA adds to the noise figure).
- Via-fence both sides of RF traces. Stitch GND vias across the whole board.
- QPL9503 and LTC5582 paddles fully soldered, via arrays to GND.
- Board 50×50mm, patch dead center. Put mounting holes and the connector
  symmetrically, or as far from the patch as possible, to keep the
  antenna's surroundings symmetric.

## Open — needs datasheets

- [x] Taoglas DCP.5900.12.4.A.02
- [x] 3.3V LDO: TPS7A2033PDBVR
- [ ] 5.8GHz bandpass filter: Mini-Circuits BFCN-5750+ vs Johanson
      5515BP15C725 (need both datasheets to compare passband, insertion
      loss, rejection at 2.4GHz, footprint)
