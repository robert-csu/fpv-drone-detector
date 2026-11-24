# Pico W carrier board (perfboard)

The permanent home for the beeper and motor drivers, the IMU, the power
switch, and the cable pads for the two RF boards. The Pico itself is **not
on the board**: it connects by female-female jumper wires to male pins on
the carrier. Replaces the breadboard. Decision and rationale are in
PARTS.md.

Not built yet. Pins match the current firmware (beeper GPIO14, motor
GPIO15, IMU GPIO4/5), and the driver circuit is the one bench-tested on the
breadboard (TESTING.md Phase 2.3).

## Board

- Pad-per-hole perfboard, 0.1" (2.54mm) pitch, **5×7cm, 24 × 18 holes**,
  used whole (no cutting). **Not stripboard**: these holes have no copper
  strips joining them.
- Coordinates use the board's own printed labels: **columns A-X, rows
  1-18**, viewed from the **top** (component side, labels readable).
  Column A is on the left, row 1 is at the top.

## Parts

| Part | Qty | Status |
|---|---|---|
| Perfboard, pad-per-hole, 0.1", 5×7cm | 1 | Have |
| Male header pins, 0.1" (snap off a strip) | 9 now, 12 with RF | Have |
| Female-female jumper wires | 9 now, 12 with RF | Have |
| 1N4001 diode (D3), **a spare**, not D1/D2 off the breadboard | 1 | Have. A 1N5817 Schottky is a drop-in upgrade later (see Power) |
| Slide switch, SPDT, 0.1" pins, rated ≥1A DC | 1 | Optional. A stand-in wire is used until it arrives |
| JST-SH 4-pin cable, 1.0mm pitch, pre-crimped (e.g. a Qwiic/STEMMA QT cable cut in half) | 2 | Buy before the RF boards arrive (their J1 is SM04B-SRSS-TB) |
| Insulated hookup wire, solid core, 24-30AWG | — | Longer connections on the back |
| Bare tinned wire (or trimmed resistor leads) | — | Buses and 1-hole bridges |

Everything else (S8050 ×2, 1N4001 ×2, 1kΩ ×2, 0.1µF ceramic, 10µF
electrolytic) moves over from the breadboard.

## Power

```
LiPo ─JST-PH─► Micro-Lipo charger ─BAT──► SW1 ──┬──► VBAT_SW ──► both RF boards (J1 pin 1)
                                       (stand-in│
                                         wire)  └──► D3 1N4001 ──► VSYS bus ──► beeper +, motor +
                                                                      └──jumper──► Pico pin 39
```

- **D3 is required.** The Pico's own USB port feeds VSYS through the
  Pico's internal diode at ~4.7V. Without D3, plugging in the Pico's USB to
  flash firmware would push current into the LiPo with no charge control.
  D3 blocks that, so with D3 in place USB and battery can be connected at
  the same time.
- **1N4001 drop is ~0.8V** under load (a 1N5817 would be ~0.3V). VSYS sits
  ~3.4V on a full cell, ~2.9V at 3.7V. The Pico runs down to 1.8V, so it
  doesn't care; the beeper is a bit quieter and the motor a bit weaker.
  Re-run the beeper/haptic checks after step 4. If either is too weak,
  swap in a 1N5817 in the same holes, same orientation.
- **The RF boards take VBAT_SW, before D3**, not VSYS. Their 3.3V LDO
  needs ≥3.4V in. Behind D3 they would lose most of the cell's capacity.
- **SW1 sits after the charger**, so the battery still charges with the
  device off. Until a switch is fitted, a wire stands in for it (always
  on): **unplug the battery's JST to turn the device off.**
- **Battery GND goes straight to the board's GND bus** (W1), so motor and
  RF current return to the battery on the board, not through the Pico's
  jumper wires.

## Layout (top view)

Codes are explained in the tables below. `.` = empty hole. `|` / `-` = bare
wire on the back joining holes along that column / row. `V=` / `G=` / `S=`
= VSYS / GND / VBAT_SW bus (bare wire on the back along that row). Two-digit
numbers are **male pins, labelled with the Pico pin they jumper to**.

```
     A  B  C  D  E  F  G  H  I  J  K  L  M  N  O  P  Q  R  S  T  U  V  W  X
  1  .  .  .  .  .  .  .  .  .  .  .  .  36 08 07 06 .  .  .  .  .  .  .  .
  2  .  .  .  .  .  .  .  .  .  .  .  .  |  |  |  |  .  .  .  .  .  .  .  .
  3  sO S= S= S= S= S= S= S= S= 3A vB .  Vc Gn SC SD xd xc a0 in .  .  .  .
  4  sC B+ .  .  .  .  .  .  .  d3 .  .  .  .  .  .  .  .  .  .  .  .  .  .
  5  sx .  .  B- -  38 .  .  .  d3 .  .  .  .  .  .  .  .  .  .  .  .  .  .
  6  .  .  .  .  .  .  .  39 .  d3 .  .  .  .  .  .  .  .  .  .  .  .  .  .
  7  V= V= 1K V= V= V= V= 2K V= 3K C+ .  .  .  .  .  .  .  .  .  .  .  .  .
  8  .  .  .  b+ .  .  .  .  m+ cc C- .  .  .  .  .  .  .  .  .  .  .  .  .
  9  .  .  .  .  .  .  .  .  .  .  |  .  .  .  .  .  .  .  .  .  .  .  .  .
 10  .  .  .  .  .  .  .  .  .  .  |  .  .  .  .  .  .  .  .  .  .  .  .  .
 11  .  .  1A b- .  .  .  2A m- cc |  .  .  .  .  .  .  .  .  31 28 32 .  .
 12  1E 1B 1C .  .  2E 2B 2C .  .  |  .  .  .  .  .  .  .  .  |  |  .  .  .
 13  |  1R .  .  .  |  2R .  .  .  |  .  .  .  .  .  .  fV fG fD fG .  .  .
 14  |  .  .  .  .  |  .  .  .  .  |  .  .  .  .  .  .  |  |  .  |  .  .  .
 15  |  .  .  .  .  |  .  .  .  .  |  .  .  .  .  .  .  |  |  .  |  .  .  .
 16  |  .  .  .  .  |  .  .  .  .  |  19 .  .  .  .  .  rV rG rD rG .  .  .
 17  |  1R i1 .  .  |  2R i2 .  .  |  20 .  .  .  .  .  .  |  .  |  .  .  .
 18  G= G= G= G= G= G= G= G= G= G= G= 18 G= G= G= G= G= G= G= G= G= .  .  .
```

The GY-521 body sits over **M4-T9** (header on row 3). D3's body sits over
J4-J6 (`d3`). Keep those holes empty.

### Parts and pads

| Code | Hole(s) | What | Orientation |
|---|---|---|---|
| 1E 1B 1C | A12, B12, C12 | Q1 S8050 (beeper) emitter/base/collector | Flat face toward row 18 |
| 2E 2B 2C | F12, G12, H12 | Q2 S8050 (motor) | Flat face toward row 18 |
| 1R / 2R | B13-B17 / G13-G17 | R1 / R2 1kΩ base resistors | Either way |
| 1K 1A / 2K 2A | C7-C11 / H7-H11 | D1 / D2 1N4001 flyback | **Stripe (K) at row 7**, on the VSYS bus |
| cc | J8-J11 | C2 0.1µF ceramic across the motor | Either way. Bend the leads to the 0.3" span |
| C+ C- | K7 / K8 | C1 10µF electrolytic, VSYS-GND | **+ lead on the VSYS bus (row 7)** |
| b+ b- | D8 / D11 | Beeper wire pads | Beeper + to b+ |
| m+ m- | I8 / I11 | Motor wire pads | Red to m+, blue to m- |
| i1 / i2 | C17 / H17 | Driver inputs (from GPIO14 / GPIO15) | — |
| 3A 3K | J3 / J7 | D3 1N4001, standing vertical | **Stripe (K) at J7, on the VSYS bus** |
| sO sC sx | A3 / A4 / A5 | SW1 slide switch: out / common / unused | Slider over the board's left edge. Until it's fitted, the A3-A4 stand-in wire replaces it |
| B+ B- | B4 / D5 | Battery wires from the charger's BAT / GND pads | — |
| vB | K3 | VBAT_SW tap for the RF boards | — |
| Vc Gn SC SD xd xc a0 in | M3-T3 | GY-521 IMU header: VCC GND SCL SDA XDA XCL AD0 INT | Body over M4-T9. **Match these to the silkscreen on your GY-521.** Solder all 8 pins for strength; only the first 4 are wired |
| fV fG fD fG | R13-U13 | Front RF cable: J1 pins 1-4 (VBAT, GND, DET_OUT, GND) | See "RF cables" |
| rV rG rD rG | R16-U16 | Rear RF cable, same order | See "RF cables" |

### Male pins → Pico (female-female jumpers)

| Pin hole | Pico pin | Signal | When |
|---|---|---|---|
| F5 | 38 | GND (power) | Step 3 |
| H6 | 39 | VSYS | Step 3 |
| L16 | 19 | GPIO14 → beeper driver | Step 4 |
| L17 | 20 | GPIO15 → motor driver | Step 4 |
| L18 | 18 | GND (drivers) | Step 4 |
| M1 | 36 | 3V3(OUT) → IMU VCC | Step 5 |
| N1 | 8 | GND (IMU) | Step 5 |
| O1 | 7 | GPIO5 / SCL | Step 5 |
| P1 | 6 | GPIO4 / SDA | Step 5 |
| T11 | 31 | GPIO26 / ADC0 ← front detector | Step 6 |
| U11 | 28 | GND (RF) | Step 6 |
| V11 | 32 | GPIO27 / ADC1 ← rear detector | Step 6 |

Write each pin's Pico number next to it on the board in marker. **Never
jumper to Pico pins 37** (3V3_EN; grounding it turns the 3.3V rail off,
and it sits right between 36 and 38), 40 (VBUS), 30 (RUN), 33 (AGND), or
35 (ADC_VREF). Keep the IMU jumpers (M1-P1) as short as practical.

### Bridges on the back (bare wire or a solder bridge between adjacent holes)

| Bridge | Joins |
|---|---|
| Row 7, A-K | VSYS bus (includes 1K, 2K, 3K, C+ leads) |
| Row 18, A-U | GND bus (drivers, pin 18, and RF grounds) |
| Row 3, A-K | VBAT_SW: switch out, D3 anode, vB |
| A3-A4 | **SW1 stand-in** (remove when the switch is fitted) |
| A4-B4 | B+ to switch common |
| D5-E5-F5 | B- to pin 38 |
| H6-H7 | Pin 39 to VSYS bus |
| D7-D8, I7-I8 | b+ / m+ to VSYS |
| C11-D11, H11-I11 | Diode anode to b- / m- |
| C11-C12, H11-H12 | Diode anode to collector |
| B12-B13, G12-G13 | Base to resistor |
| B17-C17, G17-H17 | Resistor to input pad |
| Col A rows 12-18, col F rows 12-18 | Emitters to GND bus |
| I8-J8, I11-J11 | C2 across the motor pads |
| Col K rows 8-18 | C1 − to GND bus |
| Cols M, N, O, P rows 1-3 | Pico pins 36/8/7/6 to IMU VCC/GND/SCL/SDA |
| Col R rows 13-16 | Front and rear VBAT pads |
| Col S rows 13-18, col U rows 11-18 | RF GND pads, pin 28, and the GND bus |
| T11-T12-T13 | Pin 31 to front DET_OUT |

After each group, check with the meter that **neighbouring columns/rows
aren't bridged**, especially M-P rows 1-3 (four parallel runs) and D5 vs.
the VBAT_SW row above it.

### Insulated wires (on the back)

| Wire | From | To | Net |
|---|---|---|---|
| W1 | B- (D5) | GND bus (E18) | Battery GND |
| W2 | i1 (C17) | Pin L16 | GPIO14 → beeper driver |
| W3 | i2 (H17) | Pin L17 | GPIO15 → motor driver |
| W4 | vB (K3) | fV (R13) | VBAT_SW → RF boards |
| W5 | rD (T16) | Pin V11 | GPIO27 ← rear detector |

Leave the IMU's XDA, XCL, AD0, and INT unconnected (AD0 is pulled low on
the GY-521, so the address stays 0x68).

## Off-board items

- **Pico:** off the carrier, mounted beside it in the enclosure, connected
  only by the jumpers above. Once everything works, tape or hot-glue the
  jumper bundle: motor vibration can work Dupont connectors loose.
- **Motor:** on its own leads, glued to the enclosure wall, **not** to the
  carrier. The bench test measured its vibration on the IMU through a
  table, so keep it off the board the IMU is mounted on.
- **Beeper:** on short leads, next to a sound hole in the enclosure. It's
  12mm across and would sit on top of D1/Q1 if mounted on its pads.
- **IMU:** solder the GY-521's header straight into the carrier (no
  socket), and put a foam tape pad under its far edge (around row 8). It
  has to move rigidly with the device.
- **Charger:** wired to B+/B-, mounted where its USB-C port reaches the
  enclosure edge.

## RF cables

The RF board's J1 order is **1 VBAT, 2 GND, 3 DET_OUT, 4 GND**. **Ignore
the wire colours.** On a Qwiic/STEMMA QT cable the red wire would land on
our GND pin. Identify the wires like this, with the cable plugged into an
**unpowered** RF board:

1. Find the two wires that beep together on continuity. Those are GND
   (pins 2 and 4).
2. The wire between them is pin 3, DET_OUT.
3. The outer wire next to a GND wire is pin 1, VBAT.

Label each cable FRONT or REAR. **Never plug a Qwiic/STEMMA sensor into
these cables.**

## Build order

Test each stage before starting the next. Leave the Pico's jumpers
unplugged until step 4.

1. **Mark.** Print the layout and mark the key holes on the board with a
   fine marker: the bus rows (3, 7, 18), the male pin holes with their Pico
   numbers, and the IMU outline M3-T9.
2. **Male pins.** Snap the strip into a 1×4 (M1-P1), a 1×3 (L16-L18), and
   two singles (F5, H6). Plug a jumper onto each while soldering to keep
   it straight. (T11-V11 waits for step 6.)
3. **Power zone** (D3, A3-A4 stand-in, B+/B-, row 3 bus, D5-E5-F5,
   H6-H7, and the row 7 bus between H7 and J7). Plug in the battery:
   - K3 (vB) ≈ battery voltage.
   - J7 / H6 (VSYS) a little below battery voltage. The full ~0.8V drop
     only shows up under load.
   - Battery out: H6 to F5 and K3 to F5 are not a short.
4. **Driver block** (both channels, rest of the row 7 bus, row 18 bus,
   W1-W3, beeper and motor leads).
   - Before power: H6 (VSYS) to L18 (GND) is not a short. The meter may
     climb briefly as C1 charges.
   - Jumper F5→38, H6→39, L16→19, L17→20, L18→18. Run
     `haptic_check.py` and `beeper_check.py`.
5. **IMU** (header M3-T3, bridges M-P rows 1-3). Jumper M1→36, N1→8,
   O1→7, P1→6. Run `imu_check.py`, then `imu_haptic_check.py`. Expect
   **0 I2C errors with the motor running**. This confirms the noise caps
   still work in the soldered layout (they took the breadboard from 272
   errors to 0).
6. **RF pads** (pads, bridges, W4-W5, pins T11-V11 and cables, once the
   sector boards arrive).
   - With the battery in and the RF boards unplugged: R13/R16 ≈ battery
     voltage, and T13/T16 are not shorted to GND.
   - Jumper T11→31, U11→28, V11→32, then follow TESTING.md Phase 0
     step 7 (Pico ADC read).

**LiPo safety:** solder B+/B- with the battery unplugged, and never let the
iron or a stray lead bridge B+ to B-. With the A3-A4 stand-in fitted, the
board is live whenever the battery is plugged in.
