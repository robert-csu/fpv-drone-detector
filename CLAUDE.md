# FPV Drone Detector

CS370 term project. A passive 5.8 GHz early-warning detector for FPV attack
drones, meant to give a civilian about 20 s to find shelter (design target:
800 m at a 40 m/s dive). It only senses and alerts. It has no jamming,
spoofing or transmit capability.

Status (2026-12-09): the Pico W prototype is built and has run on hardware.
The 800 m / 20 s range target has NOT been measured (no real drone video
transmitter was available). Do not state range figures as results; they are
link-budget estimates.

## Team and ownership

- Robert O'Neil: all Pico firmware (C). Joint with Alex: hardware (RF boards,
  perfboard, wiring, actuator and sensor tests).
- Alex: porting the firmware to a Raspberry Pi 4 (uses an Arduino Mega 2560 as
  the ADC). His transcripts are his own.
- Sessions are personal. Each partner submits their own transcripts.

## How we work with the agent

- The firmware is Robert's code. Guide test-first and review it. Do not write
  or edit his source unless he asks.
- No explanatory comments in code.
- Close the loop with measurements on hardware: paste meter readings, serial
  output and log dumps before proposing the next step. Do not guess about a
  board you cannot see; say what is inferred.
- Do not add computer-generated or simulated data to EVALUATION.md. Report only
  measurements from the device and state what was not measured.
- No new hardware and no buttons on the device (decided Nov 24).
- Datasheets are local: ask for the PDF instead of web-fetching it.

## Layout

- `firmware/pico/core/`: hardware-free logic (window, features, baseline,
  wobble, trend, detect, fusion, health, imu_health, alert, pattern, soak,
  logfmt, app). No heap and no `pico/` or `hardware/` includes: enforced by
  `tools/run_all_tests.sh`.
- `firmware/pico/drivers/`: Pico-only code (`rf_adc.c` ADC + DMA,
  `imu_i2c.c`, `flash_log.c`, `alert_out.c`).
- `firmware/pico/app/main.c`: the single main loop, paced by the DMA IRQ.
- `firmware/pico/tests/`, `tools/`: host tests, scenarios, replay, fuzz,
  mutation, coverage.
- `hardware/`: KiCad RF sector board (50x50 mm), 2x2 panel, fab outputs.
- `documentation/`: DESIGN.md (as it ended, with changelog in section 9),
  EVALUATION.md, PROMPTLOG.md, REFLECTION.md, PARTS.md, RF_BOARD.md,
  WIRING.md, CARRIER_BOARD.md, TESTING.md, `soak/` (raw logs), `architecture/`.
- `transcripts/`: raw Claude Code `.jsonl` sessions.

## Build, test, flash

- Host tests: `cd firmware/pico && make test` (runs `tools/run_all_tests.sh`).
  Other targets: `make coverage`, `make fuzz`, `make mutate`.
- Pico firmware: `cmake -S firmware/pico -B firmware/pico/build-pico` with
  `PICO_SDK_PATH` set, then build. Flash `fpv.uf2` by holding BOOTSEL.
- Silent build (alerts logged but never sounded): configure with
  `-DFPV_SILENT=ON`. Default is OFF.
- USB serial (115200): `m` toggles the live monitor, `d` dumps the flash log,
  `t` cycles test tiers, typing `ERASE` wipes the log and reboots.
- From WSL the Pico needs `usbipd attach`; the device may reappear as a new
  `/dev/ttyACM*` number after a re-attach.

## Detector summary

- Two 5.8 GHz sectors (front/back), each its own board: patch antenna, QPL9503
  LNA, LTC5582 broadband detector. Read by the Pico ADC, round-robin at 250
  ksps per channel, DMA ping-pong blocks of 10 ms, 100 ms windows.
- Detection: baseline and wobble tracking, 5th-percentile quiet level, duty
  (gap) gate, least-squares slope over 5 s, 3 s confirm. Tiers 1 to 3.
  Steady sources are learned away (tier 1 for 10 s, then silent until 3 dB
  stronger).
- Second sensor: MPU-6050 IMU. A 45 degree turn or walking lowers the tier
  unless the signal is clearly stronger or rising at 1 dB/s or more.
- Faults: RF sector low (mean under 400), railed (4000 or more) or flat; 5 bad
  windows to fail, 20 good to recover. IMU lost after 5 s of failed reads. A
  fault is 3 chirps, repeated every 10 minutes.
- Lost DMA blocks are counted, not prevented. A 2 s watchdog catches only a
  hung loop, not sensor faults.
- Flash log: one 32-byte CRC slot per entry, written at once (the device has
  no battery, so unplugging cuts power). Hourly `# STATUS` heartbeat.

## Hardware as built

- Pico W on USB power (wall or laptop). There is no battery.
- Two custom RF sector boards, arrived Dec 5. LTC5582 fitted. Patch: Taoglas
  DCP.5900.12.4.A.02.
- Perfboard carrier: beeper driver, motor driver, IMU header, RF connectors.
- The AD8317 fallback was abandoned (Dec 3, output read 0 V); the custom
  boards were used instead.

## Known limitations

- Strong continuous nearby 5.8 GHz sources (a laptop, router or phone) can
  raise tier 3; the detector cannot tell them from a drone video link.
- Fibre-optic FPV drones emit no radio link, so the detector cannot sense them.
- Railed readings at power-on; a tier 3 alert once sounded 8.6 s after boot.
- The log stops when full; it is not a ring.
- Thresholds in `core/config.h` marked TBD were set from bench tests, not
  fitted to field data.
