# Progress

## Fallback detector boards — Nov 26, 2026

JLCPCB now estimates dispatch of the RF order on **Dec 3**, and it is not yet
confirmed whether that includes assembly. The final deadline is Dec 10, so we
are adding off-the-shelf detector boards **as a fallback**. The custom RF
sector boards remain the primary design and will be used if they arrive in
time to be brought up.

| Fallback part | Qty | Delivery quoted Nov 26 |
|---|---|---|
| AD8317 log detector module (SMA, 3.3-5 V) | 2 | Wed Dec 2 |
| 5.8 GHz RHCP SMA male antenna (2-pack) | 1 pack | Sat Nov 28 |

Specs, limits and what changes in firmware: PARTS.md, "Fallback detector".
Wiring: WIRING.md. Nothing about these modules has been tested yet.

## RF sector board — Oct 9, 2026

Schematic is ~75% done in `hardware/rf-sector/`. Pull and open
`rf-sector.kicad_pro` in KiCad 10. Vendor CAD files are in `hardware/lib/`
and the project already points at them, so it should open without setup.

| Block | Status |
|---|---|
| Power: JST-SH 4-pin connector (VBAT / GND / DET_OUT / GND) → TPS7A2033 3.3V LDO | ✅ Done |
| LNA: QPL9503, wired to Qorvo's 5-6GHz eval circuit, checked against the datasheet | ✅ Done |
| Filter: BFCN-5750+ between LNA and detector | ✅ Done |
| Detector: LTC5582 | ⏳ Next session |
| PCB layout: 50×50mm, 4-layer, patch centered on top, all parts on the bottom | ✅ Routed; design-review fixes applied 2026-10-13 (see hardware/rf-sector/REVIEW_ISSUES.md) |

### Signal flow

```
J1 (from Pico) ─VBAT─► U1 LDO ─+3V3─► powers U2 (LNA) and U3 (detector)

AE1 patch ─► C1 ─► U2 LNA ─► C2 ─BPF_IN─► FL1 filter ─BPF_OUT─► U3 detector ─DET_OUT─► J1 pin 3 ─► Pico ADC
```

### How to read the schematic

Two pins are connected if a wire joins them **or** if they carry the same
name:

- **Power symbols** (`GND`, `+3V3`): every symbol with the same name is the
  same net. They're drawn many times so parts don't need long wires back to
  the regulator. There is still only one 3.3V rail and one ground.
- **Net labels** (`VBAT`, `BPF_IN`, `BPF_OUT`, and later `DET_OUT`): same
  idea, used to connect blocks without running wires across the page.
- **PWR_FLAG**: not a part. It tells KiCad's electrical rules check that a
  net has a power source (needed on VBAT, GND, +3V3).
- **Unlabeled wires**: short local connections inside a block. KiCad
  auto-names these nets; the descriptive names below are just for this doc.

### Parts placed so far

| Ref | Part | Value | Footprint | Job |
|---|---|---|---|---|
| J1 | 4-pin connector | Conn_01x04 | JST SH SM04B-SRSS-TB | Cable to the Pico: power in, detector signal out |
| U1 | TPS7A2033PDBVR | 3.3V LDO | SOT-23-5 (vendor) | Makes 3.3V from the battery. Required: the LTC5582's absolute max is 3.8V and a full LiPo is 4.2V |
| C10 | Capacitor | 1µF | 0402 | Regulator input bypass |
| C11 | Capacitor | 2.2µF (10V X5R/X7R) | 0402 | Regulator output cap (needed for stability; TPS7A20 needs ≥0.47µF *effective*, and a 1µF 0402 derates to ~0.5µF at 3.3V bias) |
| AE1 | Taoglas DCP.5900.12.4.A.02 | 5.8GHz patch | THT pad, 1.0mm drill | Receives the drone's video signal |
| U2 | QPL9503TR7 | LNA | DFN-8 2×2mm (vendor) | Amplifies the antenna signal ~21dB |
| C1 | Capacitor | 10pF Hi-Q | 0402 | DC block, antenna → LNA input |
| C8 | Capacitor | 0.2pF Hi-Q | 0402 | LNA input match (shunt to GND) |
| R4 | Resistor | 4.3k | 0402 | Sets LNA bias current. Bench-tune: datasheet value is for 5V, we run 3.3V |
| C5 | Capacitor | 0.1µF | 0402 | Bypass at R4's supply end |
| L1 | Inductor | 18nH wirewound | 0402 | RF choke: feeds 3.3V into the LNA output pin, blocks RF from the rail |
| C3 | Capacitor | 1000pF | 0402 | Bypass at L1's supply end (high frequencies) |
| C4 | Capacitor | 0.1µF | 0402 | Bypass at L1's supply end (lower frequencies) |
| C2 | Capacitor | 5.6pF | 0402 | DC block, LNA output → filter (filter must not see DC) |
| C9 | Capacitor | 0.4pF Hi-Q | 0402 | LNA output match (shunt to GND, filter side of C2) |
| R2 | Resistor | 220k | 0402 | Holds the LNA's shutdown pin low = always on |
| FL1 | BFCN-5750+ | 5650-5850MHz bandpass | Mini-Circuits FV1206-4 | Passes only the FPV band; blocks 2.4GHz Wi-Fi, cellular, LNA wideband noise |

### Net connections (traced from the saved schematic)

| Net | Drawn as | Connects (ref.pin) | What it carries |
|---|---|---|---|
| **VBAT** | Label + PWR_FLAG | J1.1, U1.1 (IN), U1.3 (EN), C10 | Raw LiPo voltage, 3.0-4.2V. EN tied to IN keeps the regulator always on |
| **+3V3** | Power symbol + PWR_FLAG | U1.5 (OUT), C11, L1 (top), C3, C4, R4 (top), C5 | Regulated 3.3V supply for the RF parts |
| **GND** | Power symbol + PWR_FLAG | J1.2, J1.4, U1.2, C10, C11, C3, C4, C5, C8, C9, R2, U2.3, U2.4, U2.6, U2.8, U2.9 (paddle), FL1.2, FL1.4 | Ground. U2's NC pins 3 and 8 are grounded because the datasheet asks for it |
| Antenna feed | Wire | AE1, C1 | 5.8GHz signal from the patch |
| LNA input | Wire | C1, C8, U2.2 (RF_IN) | Signal into the LNA, after the DC block and input match |
| LNA bias | Wire | R4 (bottom), U2.1 (VBIAS) | Bias current set by R4 |
| LNA output | Wire | U2.7 (RF_OUT), L1 (bottom), C2 | Amplified signal + the LNA's DC supply (fed through L1) |
| LNA shutdown | Wire | U2.5 (SHUT_DOWN), R2 | Pulled to GND through R2 = LNA on |
| **BPF_IN** | Label | C2, C9, FL1.1 (IN) | Amplified signal, DC removed, into the filter |
| **BPF_OUT** | Label | FL1.3 (OUT) | Filtered 5.8GHz signal. Goes to the detector (not wired yet) |
| *(unconnected)* | — | J1.3 | Will be **DET_OUT** once the detector is wired |
| *(no-connect)* | ✕ | U1.4 | Unused pin on the regulator |

### Detector block — planned connections (not drawn yet)

| Net | Will connect | What it carries |
|---|---|---|
| BPF_OUT | FL1.3, C20, C22 (DNP) | Filter output |
| DET_INP | C20, C23 (DNP), R20, U3.2 (IN+) | Detector input, DC-blocked by C20 (10pF) |
| DET_INM | R20, C21, U3.4 (IN−) | R20 (91Ω) across IN+/IN− gives a 50Ω input; C21 (10pF) grounds IN− for RF |
| VCC_DET | R21 (1.5Ω from +3V3), C24 (1µF), C25 (1nF), U3.1 (VCC), R22, C26 | Filtered detector supply |
| DET_EN | R22 (0Ω to VCC_DET), U3.9 (EN) | Detector always on. EN tied to VCC per datasheet p.9; a 100k pull-up cannot source the 125–200µA EN input current and would leave EN at ~0.7–1V, below the 1V V_IH (review item B2) |
| DET_FLTR | C26 (10nF to VCC_DET), U3.10 (FLTR) | Sets output speed: fast enough to see Wi-Fi packet gaps |
| (RT1/RT2) | R23, R24 (0Ω to GND), U3.8, U3.7 | Temperature compensation disabled |
| **DET_OUT** | U3.6 (OUT), C27 (1nF to GND), J1.3 | Detector output, ~0.7V idle to ~2.4V max, read by the Pico ADC |
| GND | U3.5, U3.11 (paddle), C21, C24, C25, C27, R23, R24 | Ground |
| *(no-connect)* | U3.3 (DEC) | Allowed to float per datasheet |

C22 and C23 are "do not populate" pads, kept so the detector input match can
be tuned on the bench.

### Changes worth knowing

- The eval board's R1 is left out: it connects the LNA's shutdown pin to an
  external control, and pulling that pin high would shut the LNA off. R2
  (220k to GND) keeps it always on.
- The Taoglas patch uses KiCad's built-in through-hole pad footprint
  (`TestPoint_THTPad_D2.0mm_Drill1.0mm`, 1.0mm drill to match the datasheet)
  because no vendor footprint exists. Pad sizes and antenna keepouts get
  adjusted during layout.
- The LTC5582 will use KiCad's built-in
  `DFN-10-1EP_3x3mm_P0.5mm_EP1.65x2.38mm_ThermalVias` footprint, which
  matches the datasheet's recommended land pattern exactly (the vendor
  footprint's pads are slightly oversized).

### Sourcing

- Taoglas patch is a JLCPCB extended part (LCSC C5712008), so JLCPCB can
  fit it with the assembly order.
- LTC5582 (LCSC C580934) is currently out of stock at LCSC; expect it to go
  through JLCPCB global sourcing.

### Schedule

**Milestone: both sensor boards working by Wed Oct 28.** Final project
deadline is Dec 10.

Working backward from Oct 28:

| Date | Step |
|---|---|
| Fri Oct 9 – Sun Oct 11 | Finish schematic (detector block), then PCB layout |
| **Mon Oct 12** | **Order boards (PCBA) from JLCPCB, express shipping** |
| ~Thu Oct 22 – Fri Oct 23 | Boards arrive (~9 business days, *only if all parts are in stock*) |
| Oct 23 – Oct 27 | Bring-up: power on, measure current, tune LNA bias (R4), check detector output |
| **Wed Oct 28** | **Two sensors working** |

**Critical risk: LTC5582 stock.** It is out of stock at LCSC. If JLCPCB has to
source it globally, fab time goes from ~9 business days to 2-3 weeks and
boards ordered Oct 12 would arrive ~Oct 26 – Nov 2, too late for bring-up
before Oct 28. Check JLCPCB stock **today** by uploading a draft BOM to
their quote tool. If it isn't in stock, we need to decide early whether to
move the milestone or use a fallback for the Oct 28 demo.

Ordering on Oct 17 (the earlier target) misses Oct 28 even in the best case.
