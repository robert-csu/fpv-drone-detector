# Test Plan

How we validate the detector, from first power-on to field runs. Nothing
here has been run yet; every number below is a link-budget estimate to be
replaced by a measurement. Record results inline (date, board, value) as
each step is done.

Phases run in order. Each one depends on the numbers from the one before
it: range tests are meaningless until the LNA bias is tuned and the
detector curve is measured.

## Phase 0: Board bring-up (per sector board)

Do this on every board, including the spare, before anything else.

In plain terms: does the board draw sane power, is the amplifier (LNA)
turned up the right amount, and does the output voltage react to a 5GHz
signal? **Step 6 is the go/no-go:** if DET_OUT jumps when a phone is held
next to the patch, the board works and everything after is measuring how
well.

Tools: multimeter, bench supply with current limit (or the LiPo), a phone
with a 5GHz hotspot or Wi-Fi.

1. **Visual check.** Look under magnification for solder bridges on the
   QPL9503/LTC5582 DFNs and confirm the patch pin is soldered.
2. **Power on current-limited.** Bench supply at 3.7V (battery voltage),
   limit ~300mA, into J1 VBAT. Expected draw is ~100mA per board (LNA
   ~56mA at 5V spec, less at 3.3V, + LTC5582 41.6mA + LDO). A much
   higher draw means a short; stop.
3. **Rails.** LDO output 3.3V; VCC_DET within 3.1-3.5V (expected
   ≈ 3.24V).
4. **LNA bias (R4).** R4 = 4.3k is the datasheet value for 5V; at 3.3V
   it gives less current. There's no LNA test point, so get its current
   by subtraction:
   - I_total: multimeter (mA range) in series with J1 pin 1.
   - I_det: voltage across R21 (1.5Ω, LTC5582 VCC feed) ÷ 1.5Ω.
     Expect ≈ 62mV → 41.6mA.
   - I_LNA ≈ I_total − I_det (LDO quiescent current is negligible).

   Target ≈ 56mA, **never above 90mA** (QPL9503 max). Lower R4 = more
   current. Tune on a spare board first (4 built, 2 needed), then copy
   the value to the others. Record:

   | Board | R4 | I_total | V(R21) | I_LNA |
   |---|---|---|---|---|
   | | | | | |
5. **Detector output, no signal.** DET_OUT (J1 pin 3) with no
   transmitter nearby = the noise floor voltage. Expect ≈ 0.69V
   (RF_BOARD.md). Record it. It should be stable over a few minutes. A
   reading near 0V means the detector is off (check EN / R22 = 0Ω).
6. **Detector output, any signal.** Hold a phone running a 5GHz Wi-Fi
   speed test near the patch: DET_OUT must move. This is just a sign of
   life, not a measurement.

   From here on, DET_OUT converts to power at the detector input with the
   LTC5582 datasheet slope (to be replaced by the Phase 1.1 fit):

   ```
   P_det (dBm) = DET_OUT / 0.0309 − 74.7      (31mV per dB)
   ```
7. **Pico ADC read.** Wire J1 to the Pico (GPIO26/27) and confirm the
   ADC reading matches the voltmeter.
8. **Pico ADC throughput** (`firmware/pico/adc_rate_check.py`, no RF board
   needed). Target: 500 ksps total round-robin (250 ksps per sector),
   sustained, with feature extraction finishing each 10 ms block in time.

   2026-10-28, Pico W, inputs floating:
   - Plain `read_u16()` loop: 105 ksps total. DMA is required.
   - DMA with DIV.INT = 95 (nominally 96 clocks/sample): **249.5 ksps**,
     half the target; every other conversion trigger is lost. clk_adc
     confirmed at 48 MHz (divider 0x100).
   - DMA with DIV = 0 (back-to-back): **498 ksps**, no FIFO overflow.
     Use DIV = 0.
   - **PASS** with DIV = 0: sustained ping-pong DMA for 5 s at
     **499.7 ksps** (500/500 blocks, 0 late, no FIFO overflow). Viper
     features (mean/max/gap count, both sectors): 3.22 ms avg, 3.23 ms
     worst per 10 ms block = **32% of one core**. Not yet measured
     alongside the IMU pipeline on the other core.

## Test rig

The sector board has **no RF input connector**: the patch feeds the LNA
directly (RF_BOARD.md). So all RF tests are **radiated**, not conducted.
Range is simulated by attenuating the transmitter, not by moving it.

```
VTX ──► SMA attenuators ──► RHCP antenna  ~~~ fixed distance (3m) ~~~  sector board
                (or programmable step attenuator)
```

### Parts

| Item | Purpose |
|---|---|
| Analog VTX, adjustable power (25mW min), SmartAudio/Tramp | Test transmitter. With no camera it still sends a continuous carrier, which is fine for an energy detector. |
| 5V / 2S supply for the VTX | Check the VTX's input range. |
| SMA attenuators, DC-6GHz, ≥1W: 10 + 20 + 10dB | Simulate range. The one at the VTX takes full output power. |
| 50Ω SMA dummy load | Power up / change channels without radiating. |
| RHCP antenna + one linear antenna | RHCP matches our patch; linear tests the ~3dB polarization-mismatch case. |
| Optional: HMC624-based programmable step attenuator (0.5dB steps, 31.5dB, to 6GHz), driven by the Pi 4 | Scripted, repeatable approach profiles. Not PE4302 boards: those stop at ~4GHz. |
| 5GHz Wi-Fi router on channel 149-165 + two laptops running `iperf3` | Controlled interference source with a known duty cycle. |
| Tape measure, protractor/turntable | Distance and angle. |

### Range equivalence

Free-space path loss at 5.8GHz: FSPL(dB) = 20·log₁₀(d_m) + 47.7.

| Distance | FSPL |
|---|---|
| 3m (bench) | 57.3dB |
| 100m | 87.7dB |
| 400m | 99.8dB |
| 800m | 105.8dB |

To make a VTX 3m away look like a transmitter of power P at distance d,
attenuate by:

```
attenuation = (VTX_dBm − P_dBm) + (FSPL(d) − FSPL(3m))
```

Example: emulate a 500mW (27dBm) drone at 800m with a 25mW (14dBm) VTX:
(14 − 27) + 48.5 = **35.5dB**. Each 20dB less attenuation = the drone 10×
closer. Correct for the test antenna's gain vs. the ~2dBi assumed in
RF_BOARD.md.

### Rules

- **Never power the VTX without an antenna or dummy load attached.** It
  can destroy its output stage in seconds.
- **Licensing:** most FPV VTXs are not FCC Part 15 certified, so in the US
  transmitting with one falls under amateur rules (Part 97, 5650-5925MHz).
  Attenuated power is tiny but it is still transmitting. Get a Technician
  license or run these tests with a licensed operator (e.g. the
  university ham club).
- **Location:** a long hallway or open room, away from metal. Indoor
  multipath shifts absolute levels by several dB, so trust relative
  changes more than absolute dBm, and repeat each point a few times.
- Note the VTX channel used for every test; the BFCN-5750+ passband and
  the patch match both fall off toward the band edges.

## Phase 1: RF characterization (per sector board)

1. **Detector transfer curve.** VTX at boresight, 3m, step attenuation in
   2-3dB steps from strong to nothing. Record DET_OUT (V) vs. equivalent
   input. Fit slope and intercept, compare to the LTC5582 datasheet, and
   find the real floor. This replaces the ≈ −52dBm estimate in
   RF_BOARD.md "Range reality check".

   Also compare each point against the link-budget prediction:

   ```
   P_det = VTX_dBm − attenuation + 2 (test ant.) + 6 (patch) − 57.3 (3m) + 21 (LNA) − 2 (filter)
   ```

   e.g. 25mW VTX, 0dB attenuation → −16.3dBm → DET_OUT ≈ 1.80V. The
   measured shortfall in dB is the board's total unmodeled loss
   (antenna detuning + mismatch + trace + LNA gain at 3.3V together).
   Subtract it from the 800m budget for a measured range estimate.
2. **Sensitivity / max range.** From the curve, the attenuation where the
   signal is first reliably above the noise floor → equivalent range for
   a 25mW, 200mW, and 500mW drone. **This is the number that decides
   whether v2 needs a second LNA.**
3. **Channel sweep (antenna tuning check).** Repeat a mid-level point
   across the FPV channels (5650-5925MHz), same distance and angle.
   Expect drop-off at the edges. This is the only tuning check possible
   without an RF connector: a well-tuned patch peaks near 5800MHz; if
   the peak sits off-center or one band edge falls off hard, the patch
   is detuned (e.g. by the 50x50mm ground plane vs. Taoglas's 70x70mm).

   **RF trace impedance is not measured directly.** That needs a VNA and
   a test coupon (or cutting a coax pigtail onto a spare board). It
   doesn't matter much: the line is ~24mm, and even 40Ω or 33Ω instead
   of 50Ω costs only ~0.05dB or ~0.2dB of mismatch loss. Any real
   problem shows up in the 1.1 shortfall.
4. **Antenna pattern.** Fixed attenuation, rotate the board in 15° steps
   through 360°. Gives the real beamwidth, the depth of the side nulls,
   and the back lobe. Then repeat with **two boards mounted back-to-back**
   as in the enclosure: the left/right blind spot depth is the key
   documented limitation, so measure it.
5. **Polarization.** Swap the RHCP test antenna for the linear one; record
   the loss (expect ~3dB).
6. **Saturation.** Minimum attenuation, VTX close: confirm the output
   clips cleanly (no fold-back) and the LNA doesn't misbehave. This is
   the "drone very close" case.
7. **Response time.** Switch the VTX on/off (or toggle a step attenuator)
   and scope DET_OUT. Confirms DET_FLTR is fast enough to see Wi-Fi
   packet gaps, which the continuity feature depends on.
8. **Temperature drift.** Log the no-signal floor and a fixed-signal
   level while the board warms from cold (fridge → room, or pocket).
   Baseline tracking has to follow this drift.
9. **Board-to-board match.** Compare curves between the two (three)
   boards. The front/back ratio needs per-board calibration if they
   differ.

## Phase 2: Interference characterization

1. **Controlled Wi-Fi.** Router on channel 149-165 at 3m. Record DET_OUT
   at the full ADC rate for: idle (beacons only), light browsing, and
   `iperf3` at increasing rates up to saturation. Gives duty cycle and
   level vs. load. This is the training data for the continuity feature.
2. **VTX vs. Wi-Fi side by side.** Same level, same board: VTX alone,
   Wi-Fi alone (each load), both together. Confirms the continuity score
   separates them, and how well it holds when they overlap.
3. **Self-interference.** Run the beeper and haptic motor while recording
   the no-signal floor. Alerting must not move the readings.
   - 2026-10-21, IMU vs. haptic motor (`firmware/pico/imu_haptic_check.py`,
     IMU still, motor at 100%): without suppression caps, 272 I2C errors
     in 3s (nearly every read) even with the motor mechanically isolated,
     so electrical noise, not vibration. Adding 0.1µF across the motor +
     10µF VSYS-GND brought it to 0 errors. Motor-on noise 0.047g / 1.6°/s
     vs. 0.006g / 0.16°/s off: vibration through the table, which the
     motion classifier will see in the enclosure. Repeat for the beeper
     and for the RF floor once the sector boards arrive.
4. **Digital video (if one can be borrowed).** Record a DJI/Walksnail-
   class link once to confirm it passes the continuity test.

## Phase 3: IMU

1. **Bring-up.** GY-521 on I2C (Pico GPIO4/5 or Pi 4 pins 3/5), 3.3V.
   Configure gyro ±1000°/s, accel ±8g, ≥100Hz via FIFO.
   Check script: `firmware/pico/imu_check.py` (runs at default ±2g /
   ±250°/s; scan, WHO_AM_I, still check, then live stream).
   - 2026-10-21, Pico W, both GY-521 boards: scan 0x68, WHO_AM_I 0x68
     (genuine), 0 I2C errors over ~30s of motion + wire wiggling, all 6
     axes reached ±full scale both ways (the defaults clip in normal
     handling, so ±8g/±1000°/s is needed).
     - IMU #1: |a| 1.047g, gyro bias −6.4/+3.8/−0.1°/s, 24.9°C.
     - IMU #2: |a| 1.016g, gyro bias −0.6/+0.3/+1.5°/s, 30.7°C.
     The two boards' biases differ, so calibrate per board at startup.
2. **Static noise and bias.** Device still on a table for 5 minutes:
   gives gyro bias, accel noise, and yaw drift rate.
3. **Motion-state labels.** Wear the device and record labeled runs:
   standing, walking, running, turning 90/180°, crouching and standing
   up, sitting on a bus/car. Tune the motion classifier thresholds from
   these.
4. **Fault handling.** Pull the SDA or VCC jumper mid-run; the code must
   fall back to RF-only, not crash or hang. Also test boot with no IMU.

## Phase 4: Detection logic, offline

All detection logic is a pure function of logged samples, so it runs on a
laptop against recordings.

- **Log format (every run, from day one):**
  `t_ms, front_raw, back_raw, ax, ay, az, gx, gy, gz`, plus a notes line
  at the top (date, location, board IDs, what happened).
- **Synthetic tests:** ramps with noise, step changes, bursty signals,
  clipped signals, a dead sector, IMU dropouts, timestamp wraparound.
- **Recorded tests:** every Phase 1-3 recording becomes a test case with
  an expected result.
- **Scripted approaches:** with the programmable attenuator, play
  constant-velocity dives (attenuation following −20·log₁₀(d₀ − v·t)) at
  several speeds and transmit powers. Check that time-to-contact
  (8.686 / slope) tracks the true value.
- **Must-pass safety test:** a loud, continuous signal appearing during a
  turn (drone appearing around a corner) must alert. The IMU may lower
  confidence; it must never veto an absolute-level alert.

## Phase 5: Field tests

1. **Ambient false-alarm runs.** Wear the device for an hour or more in
   each environment: campus, downtown street, apartment building, busy
   café, near a rooftop point-to-point link if one can be found. Count
   alerts per hour. Log everything.
2. **Line-of-sight range.** Open field, VTX on a tripod at known
   distances (attenuated per the table above if needed), device worn and
   carried both ways (pocket for the Pico W, backpack for the Pi 4).
   Measures body attenuation and the real Pico vs. Pi 4 gap.
3. **Urban walk-throughs.** Walk a fixed route past corners with a
   stationary VTX placed partway along; check re-baselining behaves.

## Phase 6: Results

- **Detection vs. false alarms.** Sweep the alert thresholds over all
  recordings; plot detection rate (at each equivalent range) against
  false alarms per hour. Pick an operating point (target: ≤1 false alarm
  per hour) and report detection range at that point.
- **Warning time.** Equivalent detection range ÷ 40m/s, per drone power,
  per device. Compare against the 20s / 800m target.
- **Power.** Measured current → real battery runtime (estimate ~4.5h on
  the Pico W).
- **Known limitations to state:** stationary drone vs. stationary 5.8GHz
  infrastructure (cameras, PtP links) can't be told apart; left/right and
  overhead blind spots (measured depth from Phase 1.4); urban range is
  limited by line of sight, not by the link budget.
