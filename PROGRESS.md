# Progress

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
| PCB layout: 70×70mm, 4-layer, patch centered on top, all parts on the bottom | ⏳ After schematic |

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
