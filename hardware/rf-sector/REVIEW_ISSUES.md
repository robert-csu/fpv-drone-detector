# RF sector board: open review issues

Independent design review of `rf-sector.kicad_pcb` and `rf-sector.kicad_sch` at commit `d862b44` (50×50 mm board), run 2026-10-11. The review checked the design against the vendor datasheets.

**Fix pass, 2026-10-13 (working tree, commit pending).** B1–B3, S1–S3 and S6 are fixed in the files; S4 and P1 are order-time options; S5 is partly done (part numbers still missing for four parts). Verification after the pass: `kicad-cli pcb drc --schematic-parity --severity-all` → 0 violations (the 13 silkscreen warnings are gone too), 0 unconnected, 0 parity issues; `kicad-cli sch erc` → the one pre-existing, excluded PWR_FLAG warning only. Every edit was made with KiCad closed, through the KiCad 10 pcbnew API (library footprints via `FootprintLoad`/`FootprintSave`, the board via `LoadBoard`/`SaveBoard` with a zone refill) plus text edits for the schematic fields and the stackup block.

**Second independent pass (R2), also 2026-10-11, same commit.** It re-ran DRC (with and without zone refill), ERC, netlist, BOM, CPL and Gerber/drill exports plus a full pcbnew dump, re-read the five datasheets, and inspected per-layer copper exports and 3D renders. It confirmed B1–B3 and S1–S6 and added the items tagged **[R2]**. Where R2 added detail to an existing item it is under an **R2 check** line.

**R2 verdict: not ready to order until B1–B3 are fixed. S1–S3 are strongly recommended before ordering because they cannot be fixed after fabrication.** → *Done 2026-10-13; see the Status lines. What remains is at order time: pick JLC04161H-7628 with impedance control (S1), order POFV filled-and-capped vias (S4, also for the new B1 paddle vias), panelize (P1), and fill in the four missing LCSC numbers (S5).*

**Order target: Mon 2026-10-12. Fix every BLOCKER before ordering.**

**Order as one panel of boards with breakaway tabs, not loose singles. See P1.**

When you fix an item, change its **Status** line to `Fixed in <commit>` and say how you verified it.

## Board facts you need

- **Coordinates.** The board outline runs from (120, 70) to (170, 120) in absolute KiCad coordinates. The aux and grid origin is the board corner (120, 70). The patch body is centred at (145, 95). The patch feed pin is at (144.3, 95.0).
- **Layer use.**
  - F.Cu: solid GND. This is the patch ground plane.
  - In1: GND pour, plus the DC nets +3V3, VCC_DET and DET_OUT.
  - In2: solid GND. This is the RF reference plane.
  - B.Cu: every part except AE1, the RF traces and a GND pour.
- **Board rules.** Vias are 0.6/0.3 mm. The minimum drill rule was lowered to 0.2 mm for the U3 thermal vias.
- **RF line.** The chain runs AE1 → C1 → U2 → C2 → FL1 → C20 → U3. It is one straight line on B.Cu, at 45° down and to the right of the feed pin. Traces are 0.35 mm wide with 0.3 mm clearance to the pour.
- **Datasheets.** They are in `/mnt/c/Users/rwone/Downloads/`:
  - `Taoglas DCP.5900.12.4.A.02.pdf`
  - `ltc5582.pdf`
  - `QPL9503_Data_Sheet-1500792.pdf`
  - `TPS7A20.PDF`
  - `BFCN-5750+_dashboard.pdf`
- **Tools.**
  - KiCad CLI: `/mnt/c/Program Files/KiCad/10.0/bin/kicad-cli.exe`. It is a Windows executable, so pass paths through `wslpath -w`.
  - KiCad Python: `/mnt/c/Program Files/KiCad/10.0/bin/python.exe` with `import pcbnew`. Its SWIG bindings get unstable after `BOARD.Remove()` or after you construct an `LSET`. Do all moves and reads first, removals last, and avoid `LSET` (use `ZONE.SetLayer` for single-layer zones).
  - [R2] `kicad-cli pcb drc` accepts `--refill-zones`; R2 results were identical with and without it.
  - [R2] pcbnew notes for KiCad 10: `PCB_VIA.GetWidth()` needs a layer argument (`GetWidth(pcbnew.F_Cu)`); copper layer IDs are F.Cu 0, B.Cu 2, In1.Cu 4, In2.Cu 6; `PAD.GetFPRelativePosition()` returns y-mirrored values for back-side footprints.
- **Verify after every change.** Run `kicad-cli pcb drc --schematic-parity` and `kicad-cli sch erc`. The current baseline is 0 errors, 0 unconnected and 0 parity issues. The only remaining warnings are silkscreen ones.
- **KiCad must be closed before you write the .kicad_pcb.** Check for `~rf-sector.kicad_pcb.lck`, or run `tasklist.exe | grep kicad`.

---

## BLOCKERS

### B1. U2 (QPL9503 LNA) exposed paddle has no vias
- **Status:** Fixed 2026-10-13. Three GND vias (Ø0.5 mm pad, 0.25 mm finished drill, 0.55 mm pitch, 0.30 mm hole-to-hole) sit inside pad 9 along its long axis at (148.83, 99.94), (149.22, 99.55) and (149.61, 99.17). Pad 9 carries `zone_connect 2` (solid) in both the library footprint and the board instance. Board Setup → via protection is now *filled + capped*, which is the POFV order option. Verified: DRC clean (via diameter ≥ 0.5 and hole-to-hole ≥ 0.25 rules pass), and the bottom-side 3D render shows the three vias inside the paddle.
- **Where:** U2 pad 9, at about (149.22, 99.55) on B.Cu.
- **Problem:**
  - Pins 3, 4, 6 and 8 tie the paddle to ground through 0.25 mm traces.
  - Those traces lead to vias about 1.9 mm away.
  - The paddle also touches the B.Cu pour through thermal spokes.
  - The footprint (`hardware/lib/rf-sector.pretty/SON52P200X200X95-9N.kicad_mod`, from SamacSys/SnapEDA) contains no vias.
- **Evidence:** QPL9503 datasheet p.6, note 3: "Minimum 3 via holes are required under the backside paddle of this device for proper RF/DC grounding and thermal dissipation … final plated thru diameter of 0.25 mm."
- **Risk:** Ground inductance at 5.8 GHz with about 21 dB of gain. Expect lost gain or oscillation.
- **R2 check:** Confirmed from the via list. The nearest GND via to pad 9 is 2.0 mm away at (149.75, 97.62). Pad 9 reaches ground only through the zone's 0.3 mm thermal spokes and the 0.8 mm × 0.25 mm traces to pins 3/4/6/8. U2 sits inside the patch footprint area, so the new vias must stay tented on F.Cu (the board default already tents vias).
- **Fix:**
  - Put 3–5 GND vias inside pad 9, along its 1.65 mm long axis. Use a 0.25–0.3 mm finished drill.
  - Either add them to the footprint as numbered thermal-via pads, or place them as board vias.
  - Ask JLC for filled and capped vias (POFV) so solder doesn't wick away.
  - Make the paddle a solid zone connection.

### B2. LTC5582 EN pull-up R22 = 100k may not turn the detector on
- **Status:** Fixed 2026-10-13. R22 = `0` in the schematic and on the board. PROGRESS.md and RF_BOARD.md now say 0 Ω to VCC_DET and explain why 100k fails. Verified: ERC unchanged (only the pre-existing excluded PWR_FLAG warning), DRC parity 0.
- **Where:** In the schematic, R22 runs between VCC_DET and U3 pin 9 (EN).
- **Problem:** The 100k came from the ADI test circuit (LTC5582 p.10, Fig. 1, R3 = 100k). In that circuit, R3 is a pull-down to GND and EN is driven from outside. Here it was used as a pull-up.
- **Evidence:**
  - The EN input current is 125 µA typical and 200 µA maximum at EN = 3.3 V (p.4).
  - The turn-on threshold V_IH is 1 V minimum (p.4).
  - Fed through 100k, EN settles at roughly 1 V, which is right on the threshold.
  - Datasheet p.9 says: "If the enable function is not required, then this pin can be connected to VCC."
- **R2 check:** Confirmed. Even a purely resistive EN input (3.3 V / 125 µA ≈ 26 k) settles at about 0.7 V through 100k, below the 1 V minimum; a threshold-type input lands no better than about 1 V. Fig. 1 (p.10) shows R3 100k from EN to GND with EN driven from a test point. With R22 = 0 Ω, EN = VCC_DET also satisfies the EN ≤ VCC + 0.3 V absolute maximum (p.2).
- **Fix:** Change R22's value to `0` (or ≤1k) in the schematic. No layout change is needed. Then update the "R22 100k" mentions in PROGRESS.md and RF_BOARD.md.

### B3. The patch feed pad is a 2.5 mm ring on F.Cu, right under the patch (and on In1/In2)
- **Status:** Fixed 2026-10-13. Pad 1 of `DCP.5900.12.4.A.02.kicad_mod` and of the board's AE1 is now a front/inner/back padstack: F.Cu Ø1.4 mm, inner layers removed (`remove_unused_layers yes`, `keep_end_layers yes`), B.Cu Ø2.5 mm; drill stays 1.0 mm and F.Mask stays closed. Verified: DRC clean; the top-side render shows only the small ring under the patch. The nit about the F.Fab rectangle and the 0.1 mm silk were fixed in the same footprint edit (F.Fab now ±6 mm, silk 0.15 mm).
- **Where:** AE1 pad 1 at (144.3, 95.0). Footprint file: `hardware/lib/rf-sector.pretty/DCP.5900.12.4.A.02.kicad_mod`. The pad is `(size 2.5 2.5)` with `(layers "*.Cu" "B.Mask")` and `(remove_unused_layers no)`.
- **Problem:**
  - Taoglas p.11 shows only the 1 mm hole and a 3 mm keepout on the top side. The 2.5 mm solder ring belongs on the bottom only.
  - On the top, the 2.5 mm feed-net ring sits under the patch's bottom ground metal, which has only a Ø1.3 mm opening (p.10, bottom view). Solder mask and adhesive are all that separate them.
  - The ring leaves only 0.25 mm of gap to the F.Cu GND pour.
- **Risk:** Roughly 0.5–1 pF of shunt capacitance at the feed. That could detune the antenna.
- **R2 check:** The ring is on every copper layer, not just F.Cu. The In2 copper export shows a 2.5 mm feed-net ring inside the 3.5 mm void on In1 and In2 as well, each with a 0.5 mm gap to its plane. Rough R2 estimate of the extra shunt capacitance: top ring facing the patch base metal plus three ring-to-plane gaps (0.25 mm on F.Cu, 0.5 mm on In1 and In2) ≈ 0.5–1 pF in total, which at 5.8 GHz is on the order of 1–3 dB of mismatch and detuning, straight off the link budget. The B.Cu ring is in Taoglas's reference pattern and stays.
- **Fix:**
  - In the pad properties, set **Padstack mode → Front/Inner/Back**.
  - Front (F.Cu): about 1.3–1.4 mm (the fab's minimum annular ring). Inner: remove entirely (tick "remove unused layers", keep end layers) instead of 1.4 mm. Back (B.Cu): 2.5 mm.
  - Keep F.Mask closed and the drill at 1.0 mm.
  - Then run Update PCB from Schematic (or Update Footprint from Library), refill the zones and re-run DRC.
  - AE1 is locked on the board. Use "Override locks" in the update dialog.

---

## SHOULD-FIX

### S1. The board stackup is still KiCad's default and doesn't match JLC04161H-7628
- **Status:** Fixed 2026-10-13 in the board's stackup block: outer copper 0.035 mm, 7628 prepreg 0.2104 mm εr 4.4, inner copper 0.0152 mm, core 1.065 mm εr 4.43 (JLCPCB's published JLC04161H-7628 data, via gsuberland/jlcpcb_autogenerated_stackups). **Still required at order time: choose JLC04161H-7628 with impedance control.** RF_BOARD.md's layout rules now name the stackup.
- **Problem:** The board's stackup is the KiCad default: 0.1 mm prepreg, 1.24 mm core, εr 4.5. The 0.35 mm / 0.3 mm-gap RF trace was sized for JLC04161H-7628, which has 0.2104 mm 7628 prepreg at εr ≈ 4.4.
- **Expected impedance:**
  - On 0.21 mm prepreg: about 51–54 Ω (grounded coplanar waveguide).
  - On 0.1 mm prepreg (JLC04161H-3313): about 34 Ω.
- **R2 check:** Confirmed in the `(stackup ...)` block of the .kicad_pcb and in the exported `.gbrjob` (0.1 / 1.24 / 0.1 mm, εr 4.5). Independent estimate: ≈33 Ω on 0.1 mm, ≈50 Ω on 0.21 mm 7628 once the 0.3 mm coplanar gap is included.
- **Fix:** Enter JLC04161H-7628 in Board Setup → Physical Stackup. Choose exactly that stackup, with impedance control, when ordering. Optionally confirm the trace width in JLC's impedance calculator.

### S2. Ground stitching is very sparse (19 GND vias on the whole board)
- **Status:** Fixed 2026-10-13. 136 GND stitching vias (0.6/0.3 mm) were added, bringing the board from 27 to 166 vias: a ring of 4 at r = 2.4 mm around the feed pin (the other 4 ring positions were blocked by C1 and the RF trace), 20 fence vias along the RF line at 1.0–2.4 mm from the trace centre (closer positions were blocked by the shunt parts), 47 perimeter vias 1 mm in from the edge on a 4 mm pitch, and 65 on a 5 mm grid symmetric about the patch. Placement kept every via ≥ 2.15 mm from the pin (outside the Ø3.5 mm rule area), ≥ 0.4 mm from foreign copper and ≥ 0.35 mm hole-to-hole. The nearest F.Cu↔In2 ground via to the feed pin is now 2.4 mm away (was 3.8 mm). Verified: DRC clean, renders checked.
- **Problem:** There is no via fence along the RF line and no perimeter or grid stitching. The B.Cu grounded-coplanar side grounds are long fingers tied to In2 at only a few points. A finger longer than about 7 mm (λg/4) can resonate. Taoglas's eval board (p.15) has a full stitching grid.
- **R2 check:** Measured from the via list: GND vias near the RF line are 1.2–4 mm off-axis at 1–3 mm spacing along the line, so it is not a fence. The nearest F.Cu↔In2 ground via to the feed pin is 3.8 mm away at (145.28, 98.69), so the antenna's return current travels almost 4 mm in-plane before it can reach the In2 reference. Taoglas's p.15 eval board has a via grid of roughly 5 mm over the whole board. [R2] Also add a ring of 6–8 GND vias just outside the 3.5 mm pin keepout (via edge ≥ 1.75 mm from the pin centre) and a perimeter row about 1 mm in from the edge, which closes the plane cavities.
- **Fix:**
  - Add GND vias every 1–1.5 mm along both sides of the RF trace from AE1 to U3, about 0.5 mm from the trace edge.
  - Add a grid or perimeter row every 3–5 mm tying F.Cu, In1, In2 and B.Cu together.
  - Keep the grid symmetric around the patch.
  - Keep all vias out of the pin rule areas (Ø3 mm on F.Cu, Ø3.5 mm on the other layers, centred at (144.3, 95.0)). Those rule areas forbid vias.

### S3. GND zones use thermal-relief pad connections on all four layers
- **Status:** Fixed 2026-10-13. GND_F, GND_1, GND_2 and GND_B all use a solid pad connection; the U3 pad 5 `zone_connect 0` override was cleared (nit); zones were refilled before saving. Verified: DRC clean, 0 unconnected.
- **Problem:** The spokes add inductance on the RF shunt grounds (C8, C9, C21, C22/C23 and the FL1 GND pads) and on the U3 thermal vias.
- **R2 check:** The In2 copper export shows the U3 EP vias and the FL1 ground-pad vias joining the In2 reference plane through four 0.3 mm spokes each; C8, C9, C21, C22, C23 and U2 pins 4/6 get spokes on B.Cu. Plain board vias connect solid, so only pads (including via-pads inside footprints) are affected.
- **Fix:** Set the GND zones' pad connection to Solid, or use "thermal reliefs for PTH only". Then refill.

### S4. FL1's footprint has open vias inside its GND pads
- **Status:** Order-time, 2026-10-13: no layout change (the vias are in KiCad's stock `Filter_Mini-Circuits_FV1206-4` footprint). Board Setup via protection is set to filled + capped so the Gerber job file documents POFV; **select epoxy-filled-and-capped vias in the JLCPCB order**, which also covers the B1 paddle vias.
- **Problem:** Pads 2 and 4 contain 0.3 mm vias about ±0.59 mm from the pad centre, with solder mask open on both sides. Mini-Circuits PL-305 (BFCN datasheet p.2) says to plug them. Open, they wick solder away and can starve the filter's ground joint.
- **R2 check:** Confirmed: two 0.3 mm vias per ground pad at ±0.56 mm, with F.Mask and B.Mask open, so the openings also appear in the top ground plane 14 mm from the patch centre.
- **Fix:** Order POFV (filled and capped vias), or move the vias just outside the pads. U3's 0.2 mm EP vias have the same issue but are acceptable.

### S5. The BOM is not ready for JLC
- **Status:** Fixed 2026-10-13 (second pass, after the user chose to let JLCPCB fit and source everything). Every symbol and footprint carries `LCSC` and `MPN`; every BOM line except two now has an LCSC number verified on lcsc.com this day: AE1 C5712008; C1/C20/C21 C85874 (GJM1555C1H100JB01D); C2 C88895 (GJM1555C1H5R6CB01D); C3/C25/C27 C1523 (FH 0402B102K500NT 1 nF X7R; C3's note changed from C0G to X7R); C4/C5 C1525 (CL05B104KO5NNNC); C8 C76908; C9 C76910; C10/C24 C29266 (CL05A105KO5NNNC 1 µF 16 V); C11 C107370; C26 C15195 (CL05B103KB5NNNC); J1 C160404; R2 C25767; R4 C25899; R20 C129693 (0402WGF909JTCE, **90.9 Ω fitted for the 91 Ω design value**, 3,800 in stock); R21 C482091 (Vishay CRCW04021R50FKED 1.5 Ω, **only 80 in stock**: if JLC shows it empty, pick any 1–2.2 Ω 0402); R22–R24 C17168; U1 C2862740; U2 C470924; U3 C580934 (check stock at order time). **Left for JLC global sourcing by MPN:** FL1 BFCN-5750+ and L1 Coilcraft 0402CS-18NXGRW (neither is on LCSC; if Coilcraft reports 0402CS discontinued, its named successor is 0402DC-18NXGRW). AE1 stays in the BOM/CPL as a top-side THT part, so the order is Standard PCBA, both sides. Verified: DRC parity 0 after the field edits; panel BOM regenerated with designators ×4.
- **Problems:**
  - No LCSC or MPN fields on any part.
  - J1's value is `Conn_01x04`. It should be SM04B-SRSS-TB, LCSC C160404.
  - FL1's value is `BFCN-5750`. The real part name has a `+`.
  - The Hi-Q caps, L1 and AE1 need explicit part numbers. Without them, JLC will substitute generics for the 0.2/0.4 pF caps.

  | Ref | Part number |
  |---|---|
  | C1, C8, C9 | Murata GJM1555C1H100F / HR20B / HR40B (Hi-Q) |
  | L1 | Coilcraft 0402CS-18NXGRW |
  | AE1 | LCSC C5712008 |

- **R2 check:** `kicad-cli sch export bom` shows every LCSC/MPN/Manufacturer column empty for all 28 parts, and no part carries a voltage rating or dielectric. This is an order prerequisite, not a layout change.
- **Fix:**
  - Add an `LCSC` field to every symbol.
  - Confirm that BFCN-5750+ and LTC5582 can be global-sourced through JLC. LTC5582 was out of stock at LCSC, and Mini-Circuits parts often aren't sourceable. If not, plan to consign.

### S6. The U2 footprint geometry differs from the QPL9503 land pattern
- **Status:** Fixed 2026-10-13 in `SON52P200X200X95-9N.kicad_mod` and the board's U2: pitch 0.50 mm (pins at ±0.25/±0.75), lands 0.43 × 0.25 mm at x = ±0.915 with a 0.05 mm mask margin (0.53 × 0.35 mask), paddle 0.80 × 1.60 mm; pin-to-paddle gap is now 0.30 mm. All existing track ends still land inside the new pads. Verified: DRC clean, 0 unconnected.
- **Problem:**

  | | Footprint | Datasheet (p.6) |
  |---|---|---|
  | Pin pitch | 0.526 mm (pins at ±0.262 / ±0.788) | 0.50 mm (pins at ±0.25 / ±0.75) |
  | Pads | 0.3×0.75 at x = ±1.0 | 0.43×0.25 centred at ±0.915 |
  | Paddle | 0.85×1.65 | 0.80×1.60 |

  The outer pins land about 38 µm off. The pin-to-paddle gap is 0.2 mm instead of 0.3 mm, which raises the risk of solder bridges.
- **R2 check:** Confirmed against the p.6 package drawing (pitch 0.50, terminals 0.30 × 0.25, paddle 0.80 × 1.60) and land pattern (lands 0.43 × 0.25 at ±0.915, mask pattern 0.53 × 0.35). Footprint file: `(pad 1 smd rect (at -1 -0.788 90) (size 0.3 0.75))` … `(pad 9 smd rect (at 0 0 0) (size 0.85 1.65))`. With the board's zero solder-mask expansion the 0.2 mm pad-to-paddle gap is exactly JLC's minimum mask dam.
- **Fix:** Correct the footprint to match the datasheet, ideally together with B1, or accept the risk knowingly.

---

## ORDER REQUIREMENT: panel, not loose boards

### P1. Order all sector boards as one panel (tray) with breakaway tabs
- **Status:** Done 2026-10-13 as a KiCad panel, per the user's request for a tray in the layout itself: `hardware/rf-sector-panel/rf-sector-panel.kicad_pcb` (regenerate with `hardware/rf-sector-panel/panelize.py`, e.g. `2 3` for six boards). 2×2 boards, 118×118 mm, 6 mm rails on all four sides, 2 mm mouse-bite gaps, 5 mm tabs at the quarter points of each board's top and bottom edges only (nothing on the J1 edge), five Ø0.5 mm NPTH bites per tab edge on the board edge line (offset 0.1 mm into the gap, so the 0.5 mm copper setback keeps 0.35 mm hole-to-copper clearance), three 1 mm fiducials with 3 mm mask openings on the rails (both sides, asymmetric), labels on both rails. Panel DRC: 0 violations beyond library-path warnings; the 60 "unconnected" notes are the same net names across the four copies. Fab set in `hardware/rf-sector/fab/panel/`: Gerber zip (aux origin at the panel corner, mask subtracted from silk), `bom-panel-2x2.csv` (the user's part choices with every designator repeated per copy, 116 placements), `cpl-panel-2x2.csv` (116 rows; AE1 on Top at (33,−33), (85,−33), (33,−85), (85,−85)). Verified: PTH drill = 4 × 177 holes, NPTH = 80 bites. **Order as *Panel by Customer* (1 design, 118 × 118 mm), edge rails and fiducials "added by customer", tooling holes "added by JLCPCB".**
- **Requirement:** Every order ships as a single panel: the 50×50 mm boards side by side in a grid with a small gap between them, joined by breakaway tabs, so the tray can be snapped into individual boards after assembly. Use stamp-hole (mouse-bite) tabs, which give the gap; V-cut does not, the boards would share an edge.
- **How many:** 2 per device plus spares (CLAUDE.md). A 2×2 panel (4) covers one device with two spares; 2×3 (6) covers both devices with two spares. Decide before ordering, the panel count sets the price break.
- **How (recommended, no file changes):** at JLCPCB order time choose *Panel by JLCPCB*, enter rows × columns, pick *Stamp hole* rather than *V-cut*, and let JLC add edge rails. The rails are needed for SMT assembly anyway and carry JLC's own fiducials and tooling holes, so none are needed on the board. The single-board Gerbers, BOM and CPL stay exactly as they are; PCBA quantities are entered per single board.
- **Alternative (full control of tab positions):** build the panel yourself with the KiKit plugin (mouse bites, rails, tab placement) and upload the panel Gerbers instead. Only worth it if JLC's automatic panel puts a tab somewhere unwanted. Check that the KiKit release supports KiCad 10 before relying on it.
- **Constraints specific to this board:**
  - Keep the 0.5 mm copper setback from the board edge (already true). Stamp-hole drills sit on the outline and bite about 0.25 mm into the board.
  - J1 sits on the x = 120 edge, 1.3 mm in, with its plug overhanging that edge. Prefer no tab on that edge, or tabs only at its corners, so breaking the panel does not stress the connector and the plug gets a clean edge. JLC chooses tab positions in *Panel by JLCPCB*; if this matters, use KiKit.
  - The patch needs a square, symmetric 50×50 ground plane. After snapping, file or sand the tab nubs flush so nothing sticks out past the edge, and place tabs symmetrically (same positions on opposite edges) if you choose them yourself.
  - Do not add fiducials or tooling holes on the board itself; they belong on the rails. The board is symmetric now, keep it that way.
  - No copper may bridge between boards on the panel (JLC's panel does not do this; check a KiKit panel).
- **Depanel:** snap at the tabs by flexing, or cut the tabs with flush cutters, then deburr. If you fit AE1 yourself (see the Assembly nit), depanel first, so the snapping force never goes through the pin solder joint. If JLC fits AE1, snap gently and support the board next to the patch.

---

## NITS

- **C11 (LDO output cap).** A 1 µF 0402 at 3.3 V bias can derate to about 0.5 µF, right at the TPS7A20's 0.47 µF effective minimum (p.6). Specify a 10 V X5R/X7R part, use 0603, or use 2.2 µF. *Done 2026-10-13: C11 = 2.2 µF; specify 10 V X5R/X7R in the LCSC field when choosing the part.* [R2] No part in the BOM has a voltage rating or dielectric at all.
- **C20 / C21 (10 pF).** A 0402 10 pF self-resonates at about 3–4 GHz, so at 5.8 GHz it is slightly inductive (about +10 Ω). It works, but 2–3.3 pF would sit closer to resonance for C21. RF_BOARD.md's claim of "near series resonance at 5.8 GHz" is inaccurate. [R2] Independent estimate: ≈ +j14 Ω at 5.8 GHz; 1.5–2.2 pF would sit nearest resonance.
- **[R2] C21 placement.** C21 pad 1 at (161.53, 109.38) is 2.4 mm of 0.2 mm trace from U3 pin 4 at (161.80, 111.09), routed through R20 pad 2. ADI's Fig. 3 (p.11) puts the IN− AC ground right at the pin. Move C21 next to pin 4 and widen the IN− traces.
- **[R2] VCC_DET via next to the detector input.** The via at (159.54, 111.86) is 1.15 mm from the RF line; its Ø1.2 mm In2 antipad edge is 0.4 mm from the trace edge. It is the only signal via that close to the line. Shift it at least 1 mm further away.
- **[R2] U3 pad 5 override.** Pad 5 carries a per-pad `(zone_connect 0)` (no zone connection) in the board file, so it is grounded only through its 0.8 mm trace into the EP. Harmless, probably unintended; clear it when doing S3. *Done 2026-10-13 with S3.*
- **[R2] Signal vias near the patch.** The +3V3 via at (145.57, 101.79) cuts a Ø1.2 mm void in the F.Cu antenna ground 0.8 mm outside the ceramic edge. Keep non-GND vias a few mm clear of the patch footprint.
- **Patch hole.** The pin is Ø0.85 ±0.15 mm and the drill is 1.0 mm finished. That matches Taoglas's recommendation, but a 1.05–1.1 mm drill would add tolerance margin.
- **Silkscreen.** *Done 2026-10-13: U2/U3 refdes moved off the pads (0.8 mm text), patch silk 0.15 mm, `rf-sector v1 2026-10` added on B.SilkS at the bottom-left; DRC now reports 0 silkscreen warnings.* The U2 and U3 reference text sits on pads, which accounts for most of the DRC silkscreen warnings. Move the text. [R2] U2's refdes alone causes 9 of the 13 warnings; U3's overlaps R21 and C24. The patch footprint draws its silk at 0.1 mm (JLC minimum 0.15 mm). There is no board name or revision text on either side; add e.g. `rf-sector v1 2026-10` so the three boards can be told apart.
- **Patch footprint F.Fab rectangle.** It runs (−6,−6)…(6,5.5); it should be (6,6). Cosmetic only. *Done 2026-10-13.*
- **Docs.** RF_BOARD.md and PROGRESS.md still say 70×70 mm and "EN 100k to VCC". CLAUDE.md is already updated to 50×50. *Done 2026-10-13.*
- **ERC.** The PWR_FLAG on +3V3 is redundant, because U1 OUT drives the net. It is currently covered by an ERC exclusion in `rf-sector.kicad_pro`.
- **No mounting holes.** Taoglas's eval board uses 4 holes, symmetric about the patch. If you add them, keep them symmetric. [R2] No fiducials either; JLC does not require them for a board this size, but two on B.Cu cost nothing.
- **[R2] 0.2 mm EP vias.** Within JLC's 4-layer capability (0.15 mm minimum), but check the quote for a small-hole surcharge. If charged, switch U3 to the non-ThermalVias footprint plus 0.3 mm board vias.
- **Assembly.**
  - AE1 is a through-hole part on the top side, while all the SMT parts are on the bottom, so it needs JLC's THT or hand-solder line. Keep AE1 in the CPL: don't export with `--smd-only` or `--exclude-fp-th`.
  - Check the bottom-side rotations of U1 and U2 (SnapEDA footprints) in JLC's 3D preview.
  - [R2] `kicad-cli pcb export pos` without `--exclude-dnp` lists C22/C23; export with it. Export Gerbers and the CPL with the same origin setting (aux origin 120, 70). Also check FL1 (pin 1 toward the LNA) and J1 in the preview.
  - [R2] AE1 is the only THT part and is trivially hand-soldered. Fitting the three patches yourself avoids JLC's THT line item and the extended-part sourcing risk; the pin needs only a bottom-side solder joint. Depanel before fitting them (P1).
- **Mechanical.** J1 is about 2.9 mm tall on the bottom side. If the two boards are mounted back-to-back with their bottoms facing each other, the spacers need at least that much clearance. [R2] The mating plug also overhangs the board edge; the J1 body sits 1.3 mm inside the edge and its courtyard 0.72 mm.

---

## Checked and fine (no action needed)

- **Schematic.**
  - Schematic parity is clean, and the netlist matches the PROGRESS.md net table.
  - The QPL9503 circuit matches the eval schematic (p.3): C1 10 pF, C8 0.2 pF, L1 18 nH, C3/C4, C5 on R4, R4 4.3k, C2 5.6 pF, C9 0.4 pF.
  - R2 220k to GND keeps the LNA on (p.5, pin 5 low = on). NC pins 3 and 8 are grounded.
  - The TPS7A2033 SOT-23-5 pinout is 1 IN, 2 GND, 3 EN, 4 NC, 5 OUT (p.4). EN is tied to IN.
  - LTC5582: VCC has 1 µF + 1 nF and R21 1.5 Ω. FLTR has 10 nF to VCC (≥8 nF required). R20 is 91 Ω across IN+/IN−, with IN− AC-grounded. DEC is floating. RT1/RT2 have 0 Ω to GND, which disables temperature compensation (p.9). C27 is 1 nF.
  - FL1 pin mapping is correct, and FL1 sits between DC blocks.
  - [R2] All 21 nets match the intended topology; the only unconnected pins are U1.4 (N/C) and U3.3 (DEC), both intentional.
  - [R2] The Qorvo eval's C6/C7 (27 pF) belong to its through-calibration line, so omitting them is right. C9 sits on the output side of C2 exactly as in the eval schematic.
  - [R2] DC blocks C1, C2, C20 and C21 isolate the patch, the LNA's 3.3 V drain, the filter (no DC allowed, BFCN note 2) and the detector's 1.585 V input bias.
  - [R2] VCC_DET ≈ 3.24 V (3.3 V minus 41.6 mA × 1.5 Ω) sits inside the LTC5582's 3.1–3.5 V supply range (p.4).
  - [R2] EN tied to IN on the TPS7A20 clears V_EN(HI) = 0.9 V max; the 500 k internal pull-down is irrelevant.
  - [R2] R4 4.3k at 3.3 V will give less than the 56–65 mA quoted at 5 V; already flagged for bench tuning in RF_BOARD.md.
  - [R2] Title block has a title, date 2026-10-11 and rev 1.
- **Layout.**
  - U2 and U3 are oriented correctly, with RF entering head-on.
  - J1's pinout is correct, and its opening faces the board edge.
  - Patch footprint: the pin is 0.7 mm off-centre toward the chamfered corner (Taoglas p.10), and the silkscreen chamfer mark is correct. The 3D model agrees with the footprint. The body is at board centre.
  - The pin rule areas are Ø3.0 on F.Cu and Ø3.5 on B.Cu/In1/In2, centred on the pin.
  - B.Cu is adjacent to In2, which is solid GND. Nothing on In1 crosses the RF line.
  - [R2] Pin numbering of the U1 (counter-clockwise SOT-23-5), U2 (1–4 left, 5–8 right, pin-1 dot top-left) and U3 (KiCad DFN-10 order) footprints matches the datasheets; the back-side flip is applied consistently.
  - [R2] Patch pin offset direction re-derived from the p.10 top view: 0.7 mm toward the "DCP.12A" edge with the C0.68 chamfer on the adjacent corner; the STEP model shows the adhesive pull tab and pin dimple in matching positions.
  - [R2] FL1 footprint dimensions match PL-305 (G 4.62, K 3.02, J 1.75, M 0.99, P 0.61, R 0.99); IN pad 1 faces the LNA.
  - [R2] The RF line is dead straight: x − y = 49.30 mm at every pad centre from the pin to U3 pad 2 (23.7 mm long). C8 and C9 hang perpendicular off the line, C22/C23 sit on 0.5 mm stubs, and L1 taps the line 1.3 mm from pin 7.
  - [R2] Layer order F.Cu, In1, In2, B.Cu confirmed from the stackup block, so B.Cu references In2 across the thin prepreg. In2 is solid under the whole line except the 3.5 mm pin keepout and the one antipad listed in the nits.
  - [R2] In1 is split by the 25 mm +3V3 slot and the DET_OUT perimeter run; acceptable only because In2, not In1, is the RF reference and F.Cu is solid. The split regions reconnect around both trace ends, so there are no islands.
  - [R2] U3 EP: 6 vias, 4 paste windows (about 65 % coverage), solid zone connection on the EP itself.
  - [R2] Decoupling placement: C3/C4 at L1's supply end, C5 at R4's, C25 (1 nF) 2.3 mm from U3 VCC, C27 at OUT.
  - [R2] J1 courtyard stays 0.72 mm inside the board edge, body 1.3 mm inside, cable opening toward the x = 120 edge.
- **Fabrication.**
  - The copper pours stay 0.5 mm in from the board edge.
  - The vias and the 0.5/0.2 mm U3 thermal vias are within JLC's 4-layer capability.
  - AE1 is not DNP and is in the CPL. C22/C23 are DNP and excluded from the BOM. The aux origin is at the board corner.
  - [R2] DRC is identical with `--refill-zones`: 13 warnings, all silkscreen; 0 errors, 0 unconnected, 0 parity issues. ERC: 1 warning (the +3V3 PWR_FLAG), already excluded.
  - [R2] Minimum track and clearance in use are 0.2 mm, vias 0.6/0.3; the drill file holds 1× 1.0 mm PTH, 27× 0.3 mm vias, 4× 0.3 mm FL1 via-pads and 6× 0.2 mm EP vias.
  - [R2] Board outline is a clean 50 × 50 rectangle; no courtyard overlaps; zone island removal is on; C22/C23 are crossed out on the schematic and carry the DNP attribute, not just the value.
