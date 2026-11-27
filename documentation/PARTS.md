# Parts List

## Pico W — 5.8GHz patch antenna

**Taoglas DCP.5900.12.4.A.02** — RHCP, 12×12×4mm pin-fed ceramic chip patch
(solders to PCB, no connector), 5.1-5.89dBi. Price not yet confirmed —
[DigiKey](https://www.digikey.com/product-detail/en/taoglas-limited/DCP.5900.12.4.A.02/931-1443-ND/5962689) · [Mouser](https://www.mouser.com/ProductDetail/Taoglas/DCP.5900.12.4.A.02)

- Nominal band "5850-5925MHz DSRC" undersells it: measured return loss is
  <-10dB from ~5680MHz to beyond 6000MHz — covers DJI O3/O4 and upper
  raceband well.
- Needs a 70×70mm centered ground plane for rated performance — real PCB
  layout constraint, not just a keepout ring.
- RHCP checked against an LHCP drone risk: fine, since RHCP is the FPV
  community default (~90% of CP gear) and beats a linear antenna's
  angle-dependent fading against a maneuvering linear-TX drone.
- Rejected: WLP.4958.12.4.A.02 (linear pol, same size/price) — looked good
  on nominal band alone, but its real S11 is tuned to 5.4-5.5GHz with poor
  match at 5.8GHz. Kept as fallback if RHCP polarization mismatch bites in
  testing.

Need 2x (one per sector).

## 5.8GHz LNA (both devices, one per sector)

**Qorvo QPL9503 (order QPL9503TR7)** — $5.52, 21.6dB gain typ @5.5GHz
(18.5-22.5dB), 0.9dB NF, 56mA typ @3.3-5V, 2×2mm DFN, built-in shutdown pin.
[DigiKey](https://www.digikey.com) · Mouser · LCSC

- Input P1dB ≈ -2.6dBm (output P1dB +19dBm minus gain) — compresses on
  strong/near signals sooner than the rejected alternative below.
- Return loss 10dB/9dB @5.5GHz (looser than the alternative's 13dB/13dB
  full-band guarantee).
- Leadless package — reflow/assembly-house placement, not hand-solderable.
- Rejected: HMC717ALP3E ($15.44, 16.5dB gain guaranteed full-band 4.8-6.0GHz,
  1.1dB NF, +2.0dBm input P1dB, 73mA). Better-documented and more
  compression-tolerant — flagged upgrade path if QPL9503 saturates on
  ambient Wi-Fi or close-range targets in testing.

Need 4x total (2 sectors × 2 devices), 2x if prototyping one device first.

## 5.8GHz broadband RF detector IC (both devices, one per sector)

**Analog Devices LTC5582 (order LTC5582IDD#PBF)** — $16.35, true-RMS, 3×3mm
DFN. [DigiKey](https://www.digikey.com/en/products/detail/analog-devices-inc/LTC5582IDD-PBF/2333106) · Mouser · Arrow

At 5800MHz specifically (verified against the primary datasheet's 5800MHz
table row, not headline "40MHz-10GHz" claims):
- ±1dB dynamic range 49dB, input range -46 to +3dBm, slope 30.9mV/dB,
  intercept -74.7dBm, temp variation ±1dB.
- **Deviation from CW on a 12dB-PAR WiMAX OFDM signal: 0.2dB** — the only
  one of four candidates with real measured OFDM accuracy *at 5.8GHz*
  rather than extrapolated from lower-band data.
- 41.6mA typ — lowest current of all four candidates.
- Max RF input +18dBm (lower ceiling than the ADL parts' +21dBm).

Rejected alternatives (all checked at their real 5800MHz datasheet row):
- **AD8318** ($11-17): best temp stability (±0.5dB) and 57dB dynamic range,
  but no OFDM validation and worst input headroom (+12dBm). Fallback if
  LTC5582's 49dB range or 18dBm ceiling is a problem.
- **ADL5902** ($17.33): best dynamic range (61dB), but no 5.8GHz OFDM data,
  73mA, ±1.6dB temp drift.
- **ADL5906** ($15.48) — eliminated: marketed as ADL5902's higher-range
  upgrade, but real 5.8GHz temp drift is -2.4 to -3.6dB, worst of all four.

Need 4x total (2 sectors × 2 devices), 2x if prototyping one device first.

## Pico W — battery + charger (pocket carry)

**Battery: Adafruit 3.7V 1200mAh LiPo (#258)** — $9.95, 34×62×5mm, 23g,
JST-PH, built-in protection. [Product page](https://www.adafruit.com/product/258)
- Charge at ≤500mA (1/2C) CV/CC only — no thermistor onboard.
- Rejected: 2000mAh (#2011, $12.50, 60×36×7mm) — smaller footprint won out
  over runtime. 18650 cells rejected as too bulky for a pocket enclosure.

**Charger: Adafruit Micro-Lipo v2, USB-C (#4410)** — $5.95, MCP73831-based,
JST-PH output. [Product page](https://www.adafruit.com/product/4410)
- Default 100mA charge current; the jumper-selectable 500mA option is right
  at this battery's max charge rate, so leave it at default.
- Wire the Pico's VSYS/GND to the same JST-PH node the charger uses — runs
  fine while charging.

**Design note:** the RF chain (2× LNA + 2× detector) shouldn't run off the
Pico's `3V3(OUT)` pin (300mA cap, shared with the RP2040) — full load is
~265mA (2×56mA LNA + 2×41.6mA detector + ~70mA Pico core), leaving almost
no margin. It needs its own regulator on the custom RF PCB, tapped off
VSYS/battery. The
Pico itself is simpler: its onboard RT6150B buck-boost accepts the raw LiPo
(1.8-5.5V) directly on VSYS, and the board's VBUS/VSYS isolation diode
makes it safe to run while charging.

**Runtime at ~265mA: ~4.5h** on the 1200mAh cell (excludes intermittent
alert current).

Need 1x per Pico W device (Pi 4's battery/power bank not yet sized).

## RF board 3.3V regulator (one per sector board)

**TI TPS7A2033PDBVR** — fixed 3.3V, 300mA LDO, SOT-23-5, ~6.7µVrms noise,
~100mV dropout at our ~100mA/board load. 1µF in/out, EN tied to IN.
Required: the LTC5582's 3.8V absolute max rules out running it off the raw
LiPo (4.2V full). See RF_BOARD.md.

Need 1x per sector board (2 per device + spare board).

## 5.8GHz bandpass filter (one per sector board)

**Mini-Circuits BFCN-5750+** — LTCC, 1206 (FV1206-4), 1.85dB typ insertion
loss, ~2dB from 5550-5950MHz (covers FPV bands A/B/E/F/R), ~43dB rejection
at 2.4GHz. Sits between LNA and detector. Land pattern PL-305.

- Rejected: Johanson 5515BP15C725 (0805, 5150-5875MHz). Cuts off the upper
  FPV channels above 5875MHz, passes the 5150-5650MHz Wi-Fi band the drone
  doesn't use, 9.5dB min return loss vs ~19dB, and only a 2003 2-page spec.

Need 1x per sector board.

## Alerting — beeper + haptic motor (both devices)

**Beeper: 12085 passive magnetic buzzer, 20-pack** — 12×8.5mm, 42Ω coil,
listed 3-12V. [Amazon B0GWMC82WK](https://us.amazon.com/dp/B0GWMC82WK)
- Sold as "passive piezo" but 42Ω means it's an electromagnetic transducer —
  louder than a true piezo at 3.3V, but draws ~80mA, so it **must** be driven
  through a transistor, not straight from a GPIO (RP2040 pins are ~12mA).
- Passive: needs a PWM tone (~2-2.7kHz) to sound, so pitch and beep rate can
  both scale with threat severity.
- Rejected: Adafruit PS1240 piezo (#160) — out of stock; 5V active FPV
  beepers (9×5.5mm) — fixed pitch and rated for 5V, under-driven on the
  Pico's LiPo rail.

**Haptic: VAKTOK 10mm coin vibration motor, 8-pack** — 10×2.7mm ERM, 3V,
~10,000 RPM, red(+)/blue(−) wire leads.
[Amazon B0CC4LXNMZ](https://www.amazon.com/10000RPM-Vibration-Electronic-Button-Type-Vibrating/dp/B0CC4LXNMZ)
- Same class of part as Adafruit's vibrating mini motor disc (#1201).
  ~85mA, so also transistor-driven; PWM duty sets vibration strength.

**Driver circuit (one each for beeper and motor):** PN2222A NPN, 1kΩ base
resistor from the GPIO, 1N4148 flyback diode across the load (cathode to +),
load powered from VSYS/battery (Pico) or 5V (Pi 4) — not `3V3(OUT)`.
Pico pins: any non-ADC GPIO (keep GPIO26-28 for the detectors). Pi 4: use
hardware PWM pins (GPIO12/13/18/19). Transistors/resistors/diodes not yet
sourced.

**Motor noise suppression (required):** 0.1µF ceramic ("104") across the
motor terminals + 10µF electrolytic from VSYS to GND at the driver. Without
them the running motor broke nearly every IMU I2C read (272 errors in 3s);
with them, 0. Bench-tested 2026-10-21 (TESTING.md Phase 2.3).
Breadboard prototype used S8050 (substitute for PN2222A), 1N4001 (for
1N4148), 1kΩ, motor on GPIO15.

Need 1x beeper + 1x motor + 2x driver circuits per device.

**Pico W carrier board: perfboard (decided 2026-10-21).** The breadboard is
for bring-up only. The finished pocket build moves to a single soldered
perfboard carrier (5×7cm, 24×18 holes): both driver circuits (beeper on
GPIO14, motor on GPIO15, same through-hole parts as the breadboard), the
motor noise-suppression caps, an IMU header (GPIO4/5), battery/charger
leads, and the two JST-SH cables to the RF sector boards. The Pico sits
beside it, connected by female-female jumpers to male pins on the carrier
(updated 2026-10-22). One board for
everything, not a small board per part. The driver section is ~15×25mm,
smaller than the Pico (51×21mm). Chosen over a custom KiCad carrier PCB
because it needs no fab order or wait and reuses a circuit already proven
on the breadboard. A KiCad carrier is a possible v2 for the Dec 10 final
build if time allows; it can't arrive by Oct 28. The RF sector boards are
already ordered, so the drivers can't go on those. Hole-by-hole layout,
wiring, and build/test order: CARRIER_BOARD.md. The carrier adds two parts
to the power path: a slide switch (SW1) and a diode (D3) from battery to
VSYS. D3 is a spare 1N4001 for now (~0.8V drop); a 1N5817 Schottky
(~0.3V) is a drop-in upgrade. SW1 is a stand-in wire until a switch is
bought. D3 stops the Pico's own USB from back-feeding the LiPo
while firmware is being flashed. The RF boards tap the battery before D3.

## Fallback detector: AD8317 modules (2026-11-26)

**Fallback only.** The custom LTC5582 sector boards are still the primary
design. These modules are for the case where the boards do not arrive in time
to be brought up before Dec 10. Untested: figures below are from the seller's
listing.

One AD8317 module and one 5.8GHz RHCP antenna per sector (front and back).

| Listing figure | Value |
|---|---|
| Frequency | 1 MHz - 10 GHz |
| Input range | -60 to +5 dBm (linear -55 to 0 dBm) |
| Output | 1.6 V down to 0.4 V (**falls** as signal rises) |
| Slope | about 22 mV/dB |
| Supply | 3.3-5 V, 20 mA |
| Connectors | SMA female on RF input and on output |

**What we lose against the sector board**

- No LNA, so much shorter range. Rough link-budget estimate with a 25 mW
  transmitter: about 10 m or less.
- No bandpass filter, so Wi-Fi, cellular and other transmitters reach the
  detector.
- No OFDM accuracy data for this part at 5.8GHz (the reason LTC5582 was
  chosen).

**What changes in firmware (not done yet)**

- Output polarity is inverted and the slope differs, so `core/calib.c` and its
  constants need a version for this module, calibrated per board.
- Thresholds given in ADC counts in `core/config.h` assume the LTC5582 and a
  rising output (`DUTY_THRESHOLD_COUNTS`, `HEALTH_LOW_COUNTS`,
  `HEALTH_RAIL_COUNTS`).
- The unplugged-sensor check must stay on the **raw** reading. An unplugged
  input reads near 0, which after inversion would look like a very strong
  signal.

## IMU — second sensor (both devices)

**HiLetgo GY-521 MPU-6050 breakout** — 3-axis accelerometer + 3-axis gyro,
I2C, onboard hardware FIFO. Course handout Appendix A's suggested IMU.
[Amazon B00LP25V1A](https://www.amazon.com/HiLetgo-MPU-6050-Accelerometer-Gyroscope-Converter/dp/B00LP25V1A)
- Separate breakout wired with 4 jumpers (3.3V, GND, SDA, SCL) — no change
  to the RF sector boards. Power VCC from 3.3V, not 5V. Few-mA draw, so
  `3V3(OUT)` on the Pico is fine (unlike the RF chain).
- No magnetometer: relative heading only (gyro yaw drifts over minutes).
  Covers turn detection and step/sway rejection; gives up absolute compass
  bearing. Add a separate magnetometer board on the same I2C bus if needed.
- Typically a clone chip — normal for GY-521 boards; multi-pack covers spares.
  Headers may need soldering.
- Rejected: ICM-20948 9-DoF (has compass, but the MPU-6050 was chosen);
  MPU-9250/GY-9250 (discontinued, many clones are MPU-6500 with no
  magnetometer); BNO055/BNO085 (on-chip vendor fusion firmware — puts
  orientation logic in code we didn't write, a §3.3 risk); microphone
  (rejected by the team).

Need 1x per device.
