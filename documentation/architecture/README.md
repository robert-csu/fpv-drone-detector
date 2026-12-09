# Architecture diagrams

Sources are Graphviz `.dot`; regenerate the images after editing:

```
dot -Tsvg pico.dot -o pico.svg && dot -Tpng -Gdpi=130 pico.dot -o pico.png
dot -Tsvg pi4.dot  -o pi4.svg  && dot -Tpng -Gdpi=130 pi4.dot  -o pi4.png
```

Dashed = proposed, solid = built and tested in `firmware/pico/`. On the
Pico the IMU → ring → analysis → actuators path (`pipeline_demo.py`) and
the ADC → DMA → feature-extraction path (`adc_rate_check.py`, run
standalone) are built; the RF boards, the RF records in the ring, and the
logger are not. The whole Pi 4 diagram is proposed.

## Where the rates come from

| Arrow | Rate | Basis |
|---|---|---|
| IMU → I2C | 100 Hz × 14 B = 1.4 kB/s | `SAMPLE_MS = 10` in `pipeline_demo.py`; one burst read of accel + temp + gyro registers |
| IMU record → ring | 100 Hz × 20 B = 2 kB/s | `REC_FMT` (`<IIhhhhhh` part) in `pipeline_demo.py` |
| Ring size | 256 × 24 B = 6 KB, 2.5 s | `RING_SLOTS`, `SLOT_BYTES` in `pipeline_demo.py` |
| Detector → ADC | analog, ~70 kHz bandwidth | 10 nF FLTR cap, ~5 µs fall time (RF_BOARD.md) |
| ADC → DMA | 2 × 250 ksps × 2 B = 1 MB/s | Pico ADC 500 ksps shared by 2 channels; sized to resolve 16–34 µs Wi-Fi inter-frame gaps |

## Assumptions to confirm (proposed values)

- **RF feature record:** 24 B every 50 ms (20 Hz): timestamp, sequence
  number, and mean/peak/gap fraction per sector. Field list not final.
- **DMA blocks (measured):** ping-pong 2 × 10 ms (5000 samples each).
  `firmware/pico/adc_rate_check.py` sustained 499.7 ksps with no loss, and
  viper features took 3.2 ms per block (32% of one core); plain Python
  reads top out at 105 ksps. Needs DIV = 0, see TESTING.md Phase 0 step 8.
  Not yet measured running alongside the IMU pipeline on the other core.
- **Pico log:** features (480 B/s) + IMU decimated to 10 Hz (200 B/s) =
  680 B/s, written in 4 KB blocks (~one write per 6 s) to a circular log
  of ~600 KB, i.e. the last ~15 min. Logging every IMU sample (2 kB/s, as
  `pipeline_demo.py` does now) would fill the ~848 KB filesystem in about
  7 minutes.
- **Alert updates:** PWM duty changes at 10 Hz.
- **Pi 4:** the whole diagram depends on the Pi 4 decision (SCHED_FIFO
  capture thread, spidev + DMA, SPI ADC part TBD at ≥ 250 ksps/ch, logger
  with 1 s fsync on ext4, read-only LAN log server). The LAN server is
  only there if the handout requires a LAN interface.
