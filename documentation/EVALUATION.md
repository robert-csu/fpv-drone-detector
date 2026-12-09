# FPV Drone Detector: Evaluation Report

CS 370 term project, Robert O'Neil and Alex. Device: Pico W build (DESIGN.md §9).

**Data.** Every number in this report was measured on the real device. No simulated, replayed or computer-generated data is used.

## 1. Setup

- Hardware: Pico W, two custom LTC5582 RF sector boards (front and back), MPU-6050 IMU, beeper and haptic motor on a perfboard carrier. Powered from USB (wall adapter or laptop); no battery.
- Firmware: `firmware/pico/`, build of 2026-12-07.
- Log sources: flash log dumps in `documentation/soak/` (`soak_dump_2026-12-08d.txt` holds every entry since the last erase).

Placement during the runs: at first on a window sill in the apartment, then in a backpack while it was carried around campus (boot 70, section 4), and at the end of the day on a desk in the apartment.

## 2. Timing

| Measure | Value |
|---|---|
| Loop budget per 10 ms ADC block | 10 ms (design) |
| Worst loop time, typical boot | about 4.3 ms |
| Worst loop time, boots 76–80 | 8.5 ms at start-up, 9.9 ms over a 6 h run (boot 78), 0 blocks lost |
| Worst loop time while dumping the log over USB | 912 ms (90 blocks lost, counted) |

**What "load" means here.** The device runs one loop with no operating system, so there is no other program competing for the CPU. Load comes from extra work inside the loop itself:
- Every 10th pass finishes a 100 ms window. That pass runs the detector, prints a line over USB and, when something happens, writes a log entry to flash.
- During an alert, and while walking, a window record is also written to flash every 100 ms.
- A log dump (`d` over USB) prints every entry from inside the loop. This is the heaviest load, and the only one that has ever caused lost blocks.

Sounding the beeper and motor adds almost nothing; the PWM hardware runs them.

**Boots 76–80.** These boots reached 8.5 ms within their first 0.1 s, and boot 78 reached 9.9 ms over 6 hours, against about 4.3 ms in other boots. The cause has not been found. Even so, 9.9 ms stayed inside the 10 ms budget, and boot 78 lost 0 blocks.

Limitation: the firmware records only the worst loop time, not a distribution. TODO: if a loop-time histogram is added after the soak, put its percentiles here.

## 3. Resource footprint

| Measure | Value |
|---|---|
| Program size (flash) | 50,744 B (`arm-none-eabi-size`) |
| Static RAM (data + bss) | 40,188 B of 264 KB |
| Heap use | none; `malloc`/`free` are banned and the test script checks it |
| CPU use | worst loop time / 10 ms budget: about 43% typical, 99% worst seen |
| Event log use | 300 of 4,096 entries |
| Window log use | 13,959 of 32,768 entries |

Memory use cannot grow over 48 hours, or any length of time. Every buffer is a fixed-size static array whose size is set when the firmware is built, and the code never allocates memory while running. The test script fails if `malloc`, `calloc`, `realloc` or `free` appears in the detector code. This replaces the RSS series the handout asks for: with no allocation there is nothing to leak, so the RAM figure above holds for the whole run.

## 4. Domain metric: live false alarms

No drone or video transmitter was present at any time, so every tier 2–3 alert is a false alarm.

| Run | Duration | Conditions | Tier 2–3 alerts |
|---|---|---|---|
| Boot 68 | about 15 h | sitting at home | 1 |
| Boot 70 | about 2.7 h | carried on a laptop: walking, biking across campus, CSB 215, then sitting | 8, each 3–7 s |
| Boot 78 | about 6 h | sitting at home | 0 |
| Demo firmware (boot 1 after erase) | about 13 h | sitting on a desk next to the laptop | 7, each 3.3–4 s, all tier 3 |

Boot 70 timeline. The device was moved from the wall outlet to a laptop at about 9:15 am, so log times are converted from that start.

| Clock time | Log | What was happening |
|---|---|---|
| 9:15 | both sectors railed for up to 12 s, then recovered | power-on |
| 9:17 | IMU calibrated | |
| 9:42–9:43 | two tier 2 alerts, 3–4 s each | in class, shortly before leaving at 9:50 |
| 10:20–10:24 | front sector railed for 223 s; tier 1–2 alerts at 10:20 and 10:23 | travelling between home and campus by bike |
| 10:27 | tier 2 alert, 4 s | travelling, shortly before reaching CSB 215 at 10:35 |
| 11:00–11:01 | three tier 1–2 alerts over 46 s | in CSB 215, device taken out and its connections checked and pushed back in |
| 11:54 | tier 3 alert, 4 s, then tier 1 until 11:55 | sitting in CSB 215 |

Every false alarm while carried was short (3–46 s) and happened while the device was moving or being handled. The two quiet runs at home produced one alert in 21 hours between them.

**The demo-firmware run (December 8–9).** Seven tier 3 alerts, at 1.65 h, 2.11 h, 2.34 h, 2.38 h, 2.59 h, 3.44 h and 3.58 h after boot (log times 5,941 s, 7,599 s, 8,408 s, 8,573 s, 9,340 s, 12,389 s and 12,881 s). Each went straight from tier 0 to tier 3 and back to 0 in 3.3–4 s, with no tier 1 or 2 in between. The window records that the firmware keeps for 10 s after an alert show the same shape every time. Both sectors start strong and nearly continuous (front about 900 counts, back about 1,150–1,200, duty gap about 10–20%). Within about 1 s both drop to their usual ambient level (front about 810, back about 900, gap about 80%). The back sector falls further than the front (about 7.5 dB against about 3 dB), which fits a real source nearer the back antenna rather than an electrical glitch that would move both equally. The log keeps no windows from before an alert, so the rise itself is not recorded.

The cause was not confirmed. The device sat next to the laptop. For the first two alerts the user was away from it (bathroom, living room), so it was not the user's phone at the desk. On the evening of December 8 the laptop was put in airplane mode (the exact time was not recorded). There were no more alerts for the remaining 10 hours of the run, up to the last heartbeat at 13 h. This is consistent with background Wi-Fi traffic from the laptop (for example, scans or sync) being the source, but it is one run on one night and not a controlled test. No firmware change was made.

## 5. Fault injection

| Fault | How injected | Detected by | Response | Log evidence | Count |
|---|---|---|---|---|---|
| RF sector unplugged | pulled the RF connector | mean below 400 counts for 0.5 s | sector ignored, fault chirp; trusted again after 2 s of good signal | `# EVENT rf-front=1`, then `rf-front=0` | 22 front, 8 back |
| RF sector railed | not injected; seen at almost every power-on, and once for 223 s while being carried by bike (boot 70) | mean at or above 4000 counts for 0.5 s | same as above | `# EVENT rf-front=2` | TODO |
| IMU unplugged | pulled the IMU connector by hand (boot 78) | 3 failed reads, then 5 s down | reset attempts; confirm window doubles; fusion off | `# EVENT imu-lost`, then `imu-back` | 4 lost, 2 back |
| Main loop hang | not injected (one unexplained case) | 2 s hardware watchdog | reboot | `# BOOT reason=watchdog` (boot 20, 12/07) | 1 |
| Power cut mid-run | unplugged from wall or laptop | CRC check on every entry at dump | resume at the first empty slot | 0 `# DAMAGED` entries | about 80 boots |

TODO: the 10-minute sensor unplug during the 48 h soak, with its log lines. TODO: measured time from unplugging to the log event (needs a stopwatch run).

## 6. Mechanism comparisons

### 6.1 F: polling vs. DMA sampling (from TESTING.md, 2026-10-28)

| Method | Sustained rate |
|---|---|
| Plain `read_u16()` polling loop | 105 ksps |
| DMA, clock divider 95 | 249.5 ksps |
| DMA, divider 0 (back-to-back) | 499.7 ksps, 500/500 blocks, 0 late, no FIFO overflow |

These rates were measured with the MicroPython bring-up script (`adc_rate_check.py`) on October 28. A polling loop in C would be faster than 105 ksps, so the polling number is a lower bound.

**Conclusion.** The detector needs about 250 ksps per sector to see the short gaps between Wi-Fi packets (section 9.2 of DESIGN.md). Polling did not come close. DMA with clock divider 95 reached only half the rate, losing every other sample. Only DMA with divider 0 sustained the full rate with no FIFO overflow, so the C firmware uses that setup.

**The same mechanism over the soak runs:**

| Run | Blocks processed | Blocks lost | ADC overflows |
|---|---|---|---|
| Boot 68 (15 h) | 5,400,009 | 0 | 0 |
| Boot 70 (about 2.7 h) | 719,919 | 90 | 0 |
| Boot 78 (6 h) | 2,160,009 | 0 | 0 |

Each block is 10 ms of samples from both sectors. The only loss, 90 blocks (0.9 s), happened while the log was being dumped over USB. It was counted and logged, not hidden.

### 6.2 D: crash consistency

Since the log was last erased, the device has started up 81 times after losing power, each time by being unplugged from the wall outlet or the laptop. Every dump checks the CRC of every entry. Across all 81 power cuts, the dumps show 0 `# DAMAGED` entries, and logging resumed after each restart at the first empty slot.

**What this does not prove.** The power cuts were not timed to land in the middle of a write. Writes take a small fraction of the time (most entries are hourly heartbeats and occasional events), so most cuts probably happened between writes. A torn write being caught by the CRC is designed for, but was not observed in these runs.

### 6.3 E: watchdog

TODO: a deliberate hang test, if time allows.

## 7. 48-hour soak

**Why the soak is late.** The custom RF sector boards did not arrive until December 5. Bring-up ran on December 6, and the first soak runs started on December 7. That left no room to run a 48-hour soak twice, as the handout suggests.

**Heartbeat.** Every hour the firmware writes a `# STATUS` entry to flash: uptime, blocks processed, blocks lost, ADC overflows and worst loop time. A run is alive for as long as these keep appearing. There is no RSS field, because nothing is allocated at runtime. Every power-up writes a `# BOOT` entry with its number and reason.

**Runs so far** (all from `soak/soak_dump_2026-12-08d.txt`):

| Run | Start | Length | Hourly heartbeats | Lost / overflows | Worst loop | How it ended |
|---|---|---|---|---|---|---|
| Boot 68 | Dec 7, 4:45 pm | 15–16 h | 15 | 0 / 0 | 6.2 ms | unplugged on Dec 8 to dump the log |
| Boot 70 | Dec 8, 9:15 am | about 2.7–3 h | 2 | 90 / 0 | 912 ms (log dump) | unplugged |
| Boot 78 | Dec 8 | 6–7 h | 6 | 0 / 0 | 9.9 ms | unplugged to dump the log (5:48 pm) |
| Boot 82 (silent) | Dec 8, 5:51 pm | about 1.6 h | 1 | 203 / 0 | 2.04 s (log dump) | dumped at about 7:25 pm, then reflashed with the demo firmware |
| Demo firmware (boot 1 after erase) | Dec 8, about 7:30 pm | about 13.4 h to the morning dump (13 heartbeats) | 13 | 11 / 0 | 79.9 ms | still running at the demo; dumped at 8:51 am on Dec 9 |

None of the runs on December 7–8 reached 48 hours. Each one ended when the device was moved from the wall outlet to a computer to dump the log; there is no battery, so the move cuts power (DESIGN.md §9.3, §9.9). The power cuts did no damage: the log has 0 `# DAMAGED` entries across about 80 boots.

**What the runs show:**
- **Boot 68 (15 h, sitting at home):** both sectors read "railed" for the first few seconds after power-on, then recovered. A tier 3 alert sounded 8.6 s after power-on, during that start-up period. Nothing else happened in the next 15 hours: no faults, no alerts and no lost blocks.
- **Boot 70 (carried across campus):** covered in section 4.
- **Boot 78 (6 h):** the log shows repeated sensor faults, each detected and recovered:
  - The IMU was missing at power-on (`imu-lost` at 5 s), came back at 79 min (`imu-back`), calibrated at 87 min, and was lost again at 99 min.
  - RF faults (`rf-front=1`, `rf-back=1`, meaning a low signal) came in bursts at about 1.3–1.7 h, 2.4 h and 2.8 h. Each one was followed by recovery (`=0`).
  - 0 blocks were lost throughout.

  These were deliberate unplug tests: the IMU and the RF connectors were pulled by hand and plugged back in.

**Boot 82:** the dump taken at 5:51 pm, right after this boot, stalled the loop for 2.04 s and lost 203 blocks. That is longer than the 2 s watchdog timeout; the device kept running only because the dump routine feeds the watchdog after every entry it prints. Dump time grows with the log (0.9 s in boot 70, 2.04 s here), which is one reason the log was erased before the final run.

**Final run:** on the evening of December 8 the device was reflashed with the normal firmware (the same source with the silent option off), the log was erased, and it ran on laptop power until the demo on the morning of December 9. The morning dump (`soak/soak_dump_2026-12-09a.txt`) shows boot 1 after the erase, 13 hourly heartbeats up to t = 46,809 s (about 13 h), and no RF or IMU fault events apart from a few `rf-front` flickers in the first 5 minutes, when a loose front-board wire was being fixed (the last one at t = 264 s). The 7 tier 3 alerts are covered in section 4. 11 blocks were lost and the worst loop was 79.9 ms. Both appeared between the 2-hour and 3-hour heartbeats and did not grow afterwards. That is the hour when two log dumps were taken over USB, which most likely caused them, though this was not checked. The longest continuous run is boot 68 at 15–16 hours; across all runs the device logged about 40 hours, short of the 48-hour target.

## 8. Limitations

- Never tested against a real video transmitter, so there is no measured detection range, warning time or detection rate. Only false alarms were measured.
- Fibre-optic FPV drones send no radio video link, so this passive RF detector cannot sense them at all. Only drones with a radio downlink are in scope.
- No timing distribution, only the worst case.
- Unexplained "railed" readings at most power-ons and once for 223 s.
- The railed start-up reading can set off a real alert: in boot 68 a tier 3 alert sounded 8.6 s after power-on, while both sectors were still reading railed.
- No battery, so the pocket-carry case is untested.
- The log stops writing when full and records nothing about the dropped entries.
- TODO: anything else from DESIGN.md §9.
