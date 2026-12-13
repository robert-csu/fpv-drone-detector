# FPV Drone Detector

A passive, receive-only early-warning prototype for 5.8 GHz FPV video links. Built around a Raspberry Pi Pico W, two front/back RF sensing sectors, and an IMU, it analyzes signal changes alongside wearer motion and provides tiered audio and haptic alerts. It does not transmit or jam.

Developed by Robert O'Neil and Alex.

## Prototype measurements

- 499.7 ksps sustained ADC sampling using DMA
- 50.7 kB firmware and 40.2 kB static RAM
- 9.9 ms worst loop time against a 10 ms budget in one six-hour run, with zero blocks lost

These are prototype measurements, not validated drone-detection performance. No real drone video transmitter was available, so the 800 m / 20 s design target, detection range, and detection rate remain unverified. Ordinary 5.8 GHz sources also caused false alerts. See [the evaluation report](documentation/EVALUATION.md) for methods, results, and limitations.

## Where to look

| File | What it is |
|---|---|
| `documentation/DESIGN.md` | The design as it ended. Section 9 is the changelog of what the M2 version got wrong. |
| `documentation/EVALUATION.md` | Timing, resources, live false alarms, fault injection, the soak. |
| `documentation/soak/` | Raw, unedited flash-log dumps. `soak_log_combined.txt` joins them. |
| `documentation/PROMPTLOG.md`, `REFLECTION.md` | Robert's process documents. |
| `CLAUDE.md` | Project rules and layout for the agent. |
| `transcripts/` | Raw Claude Code sessions (`.jsonl`). |
| `hardware/` | KiCad RF sector board and its panel. |

## Host tests (no hardware needed)

Needs `gcc`, `make` and `python3` on Linux. Run from the repository root:

```
cd firmware/pico
make test
```

This builds every test with warnings as errors and with AddressSanitizer and UBSan, and runs them. A passing run ends with `ALL TESTS PASSED`. The first check also fails the build if any file in `core/` calls `malloc`, `calloc`, `realloc` or `free`, or includes a `pico/` or `hardware/` header.

Other targets: `make coverage`, `make fuzz`, `make mutate`, `make clean`.

## Build the Pico firmware

You need `cmake` (3.13 or newer), `arm-none-eabi-gcc` and the Raspberry Pi Pico SDK. It was built with SDK 2.3.1, cloned with its submodules (the build uses `lib/tinyusb`):

```
git clone --recurse-submodules https://github.com/raspberrypi/pico-sdk ~/pico-sdk
export PICO_SDK_PATH=$HOME/pico-sdk
```

Then, from the repository root:

```
cmake -S firmware/pico -B firmware/pico/build-pico
cmake --build firmware/pico/build-pico -j4
```

The result is `firmware/pico/build-pico/fpv.uf2` (about 50.7 kB of code and 40.2 kB of static RAM).

The normal build sounds alerts. To build the silent version, which logs alerts but never drives the beeper or motor, configure with:

```
cmake -S firmware/pico -B firmware/pico/build-silent -DFPV_SILENT=ON
```

## Flash

1. Unplug the Pico W. Hold the BOOTSEL button and plug it into USB. A drive named `RPI-RP2` appears.
2. Copy `fpv.uf2` onto that drive. The board restarts by itself and starts running.

The device has no battery. It runs from USB power (a wall charger or a computer). Unplugging it cuts power, and the flash log is written so that this is safe.

## Hardware it expects

Wiring and parts are in `documentation/WIRING.md`, `PARTS.md`, `RF_BOARD.md` and `CARRIER_BOARD.md`. In short: two custom RF sector boards (patch antenna, LNA and detector each) read by the Pico's ADC, an MPU-6050 IMU on I2C, and a perfboard carrier with the beeper and motor drivers. Without the RF boards connected the firmware still runs and reports both sectors as faulty (3 chirps, `rf-front=1` and `rf-back=1` in the log).

## Using it over USB serial

Open a serial terminal on the Pico at 115200 baud (for example `pyserial-miniterm /dev/ttyACM0 115200`). Single keys are commands, so type with care:

| Key | What it does |
|---|---|
| `m` | Toggle the live monitor: one line per update with each sector's voltage and state (`ok`, `low`, `railed`, `flat`), yaw and walking. |
| `d` | Dump the flash log (events, hourly `# STATUS` heartbeats and boot entries, then recorded windows). The loop pauses for about a second. |
| `t` | Cycle test tiers (off, 1, 2, 3). Each sounds for 30 s. |
| `ERASE` | Type the whole word to wipe the log and reboot. |

In WSL the Pico must first be attached with `usbipd attach --wsl --busid <id>` from Windows PowerShell. It may reappear as a different `/dev/ttyACM*` number after an attach.

## What you will hear

| Alert | Meaning |
|---|---|
| Tier 1: rhythmic buzz | A strong signal that is not rising, a risen signal that is holding near its peak, or a rise the IMU explains (the wearer turned or is walking). |
| Tier 2: constant buzz and a slow beep | A strong signal that is rising. |
| Tier 3: constant buzz and a fast beep | A strong signal rising at 0.8 dB/s or faster. |
| 3 short chirps, repeated every 10 minutes | A sensor fault (an RF sector or the IMU is lost). The log has the reason. |

## Known limits

- A strong continuous nearby 5.8 GHz source (a laptop, router or phone) can raise tier 3. The detector cannot tell it from a drone video link.
- It only detects drones that transmit a radio video link. Fibre-optic FPV drones emit no such signal and are invisible to it.
- The two sectors are front and back, so a drone arriving from the side is the weak spot.
- The log does not wrap. It stops recording when full.
