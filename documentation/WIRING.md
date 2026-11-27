# Pico W breadboard wiring

Bench prototype of the alerting and IMU side, before the RF sector boards
arrive. Parts per PARTS.md, with the breadboard substitutes S8050 (for
PN2222A) and 1N4001 (for 1N4148).

Pico pins are physical pin numbers, counted with the USB port at the top:
1-20 down the left side, 21-40 up the right side.

The Pico stays off the board (20 pins long; a mini breadboard has 17
columns) and connects by jumpers. On the mini breadboard each column's five
holes a-e are joined, as are f-j; the two halves are not joined and there
are no power rails.

## IMU (GY-521), direct to the Pico

| GY-521 | Pico pin |
|---|---|
| VCC | 36 (3V3 OUT) |
| GND | 38 |
| SDA | 6 (GP4) |
| SCL | 7 (GP5) |

Check: `imu_check.py`.

## Haptic motor, top half (rows a-e)

Q1 = S8050, flat face toward you, column 1 on the left: emitter 3c, base
4c, collector 5c. Check the printed part number's datasheet; some S8050s
use a different pin order.

| Column | a | b | c | d | e |
|---|---|---|---|---|---|
| 1 (VSYS) | Pico 39 | motor red | 1N4001 stripe | 0.1µF | jumper to 1f (beeper) |
| 3 (GND) | Pico 18 | | Q1 emitter | | jumper to 3f (beeper) |
| 4 (base) | | | Q1 base | | 1kΩ |
| 5 (collector) | 1N4001 | motor blue | Q1 collector | 0.1µF | |
| 8 (signal) | Pico 20 (GP15) | | | | 1kΩ |

- Motor runs from VSYS (pin 39), not 3V3(OUT).
- The 0.1µF ceramic ("104") across the motor is required: without it the
  running motor broke nearly every IMU I2C read (TESTING.md Phase 2.3).

Check: `haptic_check.py`, then `imu_haptic_check.py` for I2C errors with
the motor running.

## Beeper, bottom half (rows f-j)

Not yet built on this layout. Q2 = S8050 in 3h/4h/5h, same orientation as
Q1. Columns 1 and 3 get VSYS and GND from the top half via the jumpers
in 1e-1f and 3e-3f.

| Column | Parts |
|---|---|
| 1 (VSYS) | jumper from 1e, beeper +, 1N4001 stripe, 10µF + (long leg) |
| 3 (GND) | jumper from 3e, Q2 emitter, 10µF − (striped leg) |
| 4 (base) | Q2 base, 1kΩ |
| 5 (collector) | Q2 collector, beeper −, 1N4001 |
| 8 (signal) | Pico 19 (GP14), 1kΩ |

The 10µF electrolytic (VSYS to GND) is the other half of the motor noise
fix and serves both drivers. If the beeper causes I2C errors, add a 0.1µF
across it as on the motor.

Check: `beeper_check.py`, then `motion_buzz.py` with everything connected.

## Fallback RF detectors (AD8317 modules)

Only if the custom sector boards are not ready (PARTS.md, "Fallback
detector"). Not yet built or tested.

| Module | Front | Back |
|---|---|---|
| Output, center pin | 31 (GP26) | 32 (GP27) |
| Output, outer ground | 33 (AGND) | 33 (AGND) |
| Supply + | 36 (3V3 OUT) | 36 (3V3 OUT) |
| Supply - | any GND | any GND |

- Pin 36 also feeds the IMU, so both modules and the IMU share it.
- Solder to the output SMA's center pin and one outer leg, or use an SMA
  pigtail. The two must not touch. The RF input SMA takes the antenna.
- Check the supply pad labels on the module before powering it.
- Before connecting an output to the Pico, power the module and measure it:
  about 1.6 V with no signal, lower with a transmitter nearby.
- Keep the transmitter at least 0.5 m from the antennas.

## Running the scripts

`mpremote` must run on the computer the Pico is plugged into, not over SSH:
`py -m mpremote run haptic_check.py` (Windows) or
`mpremote run haptic_check.py` (Linux/macOS).
