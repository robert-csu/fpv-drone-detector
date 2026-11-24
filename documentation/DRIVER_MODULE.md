# Alert driver module (perfboard, snap-off)

Compact replacement for the breadboard drivers: beeper driver (GPIO14) +
motor driver (GPIO15) + the 10µF bulk cap, 11 × 11 holes. Two copies on one
5×7cm pad-per-hole board (24 × 18 holes), snapped apart along column L.
The IMU is **not** on the module; it stays wired straight to the Pico
(WIRING.md). Powered from the Pico's VSYS (USB power bank), so there is no
battery, switch, or D3 here. Same circuit as the bench-tested breadboard
(WIRING.md, TESTING.md Phase 2.3).

Module 1 = columns **M-W**, rows 1-11 (its header is the 4-socket strip at
M1-P1). Module 2 = columns **A-K**, rows 1-11, identical. Column L and rows
12-18 are spare / snap-off. Top view, row 1 at the top.

## Layout (module 1; module 2 = same with M→A, N→B, ... W→K)

```
      M    N    O    P    Q    R    S    T    U    V    W
  1   hG   hV   h14  h15  .    .    .    .    .    .    .
  2   |    V=   V=   V=   V=   V=   V=   V=   V=   V=   V=
  3   C1-  C1+  .    .    d1k  b+   .    .    .    d2k  m+
  4   |    .    i1   r1   d1   .    .    i2   r2   d2   c2
  5   |    .    .    r1   d1   .    .    .    r2   d2   c2
  6   |    .    .    r1   d1   .    .    .    r2   d2   c2
  7   |    .    .    r1   d1a  .    .    .    r2   d2a  c2
  8   |    .    .    r1   b-   .    .    .    r2   m-   .
  9   |    .    E1   B1   C1   .    .    E2   B2   C2   .
 10   |    .    |    .    .    .    .    |    .    .    .
 11   G=   G=   G=   G=   G=   G=   G=   G=   G=   G=   G=
```

`.` empty · `|` bare wire on the back along the column · `V=` / `G=` VSYS /
GND bus (bare wire on the back along the row). Component bodies sit on top;
the holes under them (e.g. P5-P7, Q4-Q6) stay empty.

| Code | Hole(s) | Part | Orientation |
|---|---|---|---|
| hG hV h14 h15 | M1 N1 O1 P1 | 4-socket female header → Pico **18 (GND), 39 (VSYS), 19 (GP14), 20 (GP15)** | — |
| C1- C1+ | M3 / N3 | 10µF electrolytic, standing | **Striped (−) leg in M3** |
| r1 | P4-P8 | 1kΩ, beeper base resistor | Either way |
| d1k d1a | Q2 / Q7 | 1N4001 beeper flyback | **Stripe in Q2** (on the VSYS bus) |
| E1 B1 C1 | O9 P9 Q9 | S8050 (beeper). **Not S8550** | Flat face toward row 11 |
| b+ b- | R3 / Q8 | Beeper wire pads | Beeper + to R3 |
| r2 | U4-U8 | 1kΩ, motor base resistor | Either way |
| d2k d2a | V2 / V7 | 1N4001 motor flyback | **Stripe in V2** |
| E2 B2 C2 | T9 U9 V9 | S8050 (motor) | Flat face toward row 11 |
| m+ m- | W3 / V8 | Motor wire pads | Red to W3, blue to V8 |
| c2 | W4 / W7 | 0.1µF ceramic "104" across the motor (required) | Either way; bend leads to 0.3" |
| i1 / i2 | O4 / T4 | Driver inputs (end of wires W1/W2) | — |

## Back side

Bare wire / solder bridges (each joins the listed holes and nothing else):

| Net | Bridges |
|---|---|
| GND | Column M rows 1-11 · row 11 M-W · O9-O10-O11 · T9-T10-T11 |
| VSYS | N1-N2 · row 2 N-W · N2-N3 · R2-R3 · W2-W3-W4 |
| Beeper | O4-P4 · P8-P9 · Q7-Q8-Q9 |
| Motor | T4-U4 · U8-U9 · V7-V8-V9 · W7-V7 |

Insulated wires on the back:

| Wire | From | To | Net |
|---|---|---|---|
| W1 | O1 (header GP14) | O4 | GPIO14 → beeper input (hops over the VSYS bus) |
| W2 | P1 (header GP15) | T4 | GPIO15 → motor input |

Neighbouring holes on different nets that must **not** be bridged: M2/N2
(GND/VSYS), O1-O2 and P1-P2 (signal/VSYS), P8/Q8 and U8/V8 (base/collector),
row 9 vs. row 10.

## Checks (unpowered, meter on continuity)

1. N1 (VSYS) to M1 (GND): **no** beep. The 10µF may chirp briefly while
   charging; a steady beep is a short.
2. O1 to O4 and P1 to T4: beep (W1/W2 connected). O1 to N1 / P1 to N1: no beep.
3. Q9 (beeper collector) and V9 (motor collector) to M1: no beep.

Then jumper M1→18, N1→39, O1→19, P1→20 and run `beeper_check.py`,
`haptic_check.py`, and `imu_haptic_check.py` (expect 0 I2C errors with the
motor running).

## Snapping

Build and test module 1 before module 2. To separate: score both sides
along column L (and along row 12 to drop the spare rows) with a knife and a
ruler, several passes, then snap over a table edge. Wear eye protection;
sand the edge.
