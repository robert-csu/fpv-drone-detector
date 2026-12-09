# FPV Drone Detector: Design Document (M2)

CS 370 term project, Robert O'Neil and Alex. Date: 2026-10-27 (M2); final revision 2026-12-08.

**User and problem (from the memo).** A civilian who needs about 20 s of warning to reach shelter before a combat FPV drone arrives. At the 40 m/s attack-dive speed that means detecting the drone's 5.8 GHz video downlink at about 800 m. The device is a passive receiver. It cannot jam or transmit, and it has no network dependence.

**Status of this document.** Sections 1–8 are the M2 design as submitted on 2026-10-27, kept so the changes are visible. The working device is the Pico W build: two custom LTC5582 RF sector boards, the MPU-6050 IMU, the beeper and haptic motor on a perfboard carrier, and bare-metal C firmware in `firmware/pico/`. Wherever the build differs from sections 1–8, section 9 records what changed, why, and what it cost.

## 1. Architecture

**M2 plan, superseded (see §9.1):** the graded platform is a Raspberry Pi 4 running Raspberry Pi OS, with the systems core in C17 (`-Wall -Wextra -Werror`). The Pico W build is a pocket variant that shares the sensing hardware and detection rules but is not the graded target (see section 5).

```
HARDWARE            KERNEL                  USER SPACE (each box is one process; T = thread)
-----------         ---------------         ----------------------------------------------------------
RF board front --+                          +------------------ sampler (E) -------------------+
RF board rear  --+-> MCP3008 --SPI0-->  spidev --ioctl-->  T1 rf_capture                          |
  (DET_OUT, analog)  3.3 V, 1.35 MHz   chained 3-byte xfers  10 bursts/s x 2 ch x 128 conv.       |
                                                             = 544 B/burst = 5.4 kB/s             |
                                                                  |  rf_ring (F): 64 slots=6.4 s  |
GY-521 IMU --I2C1--> i2c-dev --read(2)--> T2 imu_capture          |                               |
  (MPU-6050)  100 kHz  FIFO burst        100 Hz x 20 B = 2 kB/s   |  imu_ring (F): 256 slots=2.5 s|
                                                                  v                               |
                                           +----- POSIX shm, mmap, lock-free SPSC, seq numbers ---+
                                           |   (ring head/tail + control page: heartbeat counters)
                                           v
                                    +------------------ analyzer ----------------------+
                                    | T3 features + state machine:  10 Hz windows       |
                                    |    IDLE -> WATCH -> ALERT (hysteresis)            |
                                    | T4 log_writer  <- 10 Hz x 32 B = 320 B/s          |-> fpvd-NNNN.seg (D)
                                    +-------------------+-------------------------------+   1 write()+fdatasync/s
                                                        | AF_UNIX SOCK_DGRAM, <=10 Hz x 8 B
                                                        v
GPIO18/19 hw PWM <- /sys/class/pwm <--  +----------------- alerter -------------------+
 -> NPN drivers -> buzzer, ERM motor     |  PWM 2.4 kHz beep / motor duty; ack to analyzer|
                                         +-----------------------------------------------+
        ^ fork/exec, waitpid, SIGKILL on missed heartbeat        1 Hz heartbeat reads from control page
        |
   supervisor (E) -- parent of all three; run by systemd (Restart=always) and feeding /dev/watchdog (15 s)
        |  event + hourly heartbeat lines (O_APPEND, < PIPE_BUF) 
        v
   /var/lib/fpvd/fpvd.log  (text; 8 MiB x 8 rotation)
```

**Why this shape.** The two sensors run at different rates, over different buses, with different failure behavior, so each gets its own capture thread and its own ring. Each ring has one producer and one consumer. The rings sit in shared memory so the sampler can be killed and restarted without touching the analyzer. RF conversions are taken in short back-to-back bursts (one chained `SPI_IOC_MESSAGE` ioctl, so the kernel and SPI hardware set the 36 µs per-channel spacing, not the scheduler) every 100 ms.

**Fusion (what a threshold cannot do).** Per 100 ms window and per sector the analyzer computes mean power (in dBm, via the calibration curve), duty cycle (fraction of conversions above floor + X dB, the continuous-versus-bursty cue), a least-squares power slope over the last 5 to 10 s, and the front/rear ratio. From the IMU it computes step energy and gyro yaw rate. Rules: (a) RF power change that tracks the wearer's yaw (front and rear swap in step with the turn) is a fixed source, not a drone; (b) RF jitter that correlates with step energy is discounted before the slope is computed; (c) ALERT needs a high duty cycle and a sustained rising slope for a confirm window of 3 s. The ambient Wi-Fi rejection thresholds are **not designed yet**; they will be fit on recorded streams (section 6).

## 2. Mechanism mapping

### Mechanism F: high-rate sampling pipeline with a no-drop guarantee

**Component:** lock-free single-producer/single-consumer rings (`rf_ring`, `imu_ring`) in POSIX shared memory between the capture threads (T1 `rf_capture`, 10 bursts/s; T2 `imu_capture`, 100 Hz) and the analyzer. C11 atomics, release store on `head`, acquire load on `tail`. Every record carries a sequence number.

**Why the user needs it:** the wearer gets no warning except the beep and the haptic buzz, and the decision to alert rests on 3 to 10 s trends (duty cycle and power slope). A dropped burst is a gap in the power series that looks like the drone's signal fading, which delays or cancels the alert. A dropped run of IMU samples breaks the yaw and step compensation, so a turn is read as an approach. Silent data loss therefore means a missed or late warning. The no-drop claim rests on timing, not luck: the supervisor kills a hung analyzer after 3 s without a heartbeat, and the RF ring holds 6.4 s, so the analyzer is restarted before the ring can fill. If it ever does fill, the producer drops the newest record and counts it, so the loss shows up as a sequence break.

**Measured by:** per-record sequence numbers checked at the consumer. Report sustained burst rate, drop count and sequence gaps for both rings, idle and under CPU contention (`stress-ng --cpu 4`, 1 h), then across the 48 h soak. Target: 0 drops, 0 gaps.

### Mechanism E: multi-process architecture with a supervisor

**Component:** `supervisor` (parent) with `sampler`, `analyzer` and `alerter` children. Shared memory carries the bulk data and a control page of heartbeat counters; an `AF_UNIX` datagram socket carries alerts. The supervisor runs under systemd (`Restart=always`) and feeds `/dev/watchdog`.

**Why the user needs it:** the device is worn by someone who believes it is on duty, so a silently dead detector is worse than none. A crash in the alert PWM code must not stop sampling, and a hung analyzer must not stop the supervisor from noticing. Process boundaries are what make "kill any child and the others keep running" true.

**Measured by:** fault injection, one run per row of section 3: `kill -9` each child, unplug each sensor for 10 min, fill the disk, pull power. Report time to detect the fault (target 3 s or less), sampler restart time (5 s or less), that the other processes kept running, and that the predicted log line appeared. The 48 h soak includes one `kill -9 sampler` and one 10 min sensor unplug.

### Mechanism D: custom storage layer with a crash-consistency story

**Component:** `log_writer` thread in the analyzer. Append-only segment files (16 MiB, 256 MiB cap) with a CRC-16 on every record. It batches 10 records into one `write()` per second followed by `fdatasync()`. Events are synced immediately. On boot it scans only the last segment and truncates at the first bad CRC.

**Why the user needs it:** the log is the evidence for tuning the detector and for the 48 h soak. It must survive a power bank being unplugged mid-write, because that is how this device will actually lose power. A plain buffered text log can lose or tear records on a power cut and give no way to tell.

**Measured by:** 20 real power pulls during writes. Report records recovered against the last synced sequence number (at most 10 feature records lost per cut), corrupt records accepted (0), and recovery time (under 2 s). For write batching and fsync discipline, run `strace -c` on the analyzer for 10 min and report `write` and `fdatasync` calls per second (about 1 each) and bytes per write, against a per-record-fsync baseline.

### Considered and not chosen

**A (kernel driver):** `spidev` and `i2c-dev` already put the bus transfers in the kernel, so a custom driver would only wrap them. **B (interrupts):** the detector output is an analog level read by polling, not an event source, so there is nothing to interrupt on. **C (SCHED_FIFO):** sample spacing inside a burst is set by the SPI hardware, and burst-start jitter only matters at the 100 ms scale. We measure burst-start jitter under load (section 6) and add SCHED_FIFO to `rf_capture` if loaded p99 jitter exceeds 20 ms; the idle-versus-loaded comparison is then reported.

## 3. Failure-mode table

All log lines below are the **planned** formats. Every line is prefixed `<wall-time> <monotonic-ms> <boot-id> <level> <process>`.

| Component | How it fails | Detected by | System response | Log shows |
|---|---|---|---|---|
| RF path (RF board, cable, MCP3008) | Cable unplugged, board dead, SPI error; output stuck near 0, railed, or flat | `ioctl` error, or burst variance below ADC noise (2 LSB) for 5 consecutive bursts | Mark that sector DEGRADED; keep running on the other sector and IMU; alerter gives 3 short chirps (fault, not threat) and repeats every 10 min | `WARN sampler rf ch=1 stuck code=1023 var=0 bursts=5 -> DEGRADED(rear)`; later `INFO sampler rf ch=1 recovered` |
| IMU (I2C) | NACK or timeout; motor/beeper electrical noise (we already measured 272 errors in 3 s without suppression caps) | 3 consecutive `read` errors | Reset the MPU-6050 and retry; after 5 s unrecovered, DEGRADED: analyzer drops motion compensation and doubles the confirm window | `WARN sampler imu i2c errno=121 consec=3 -> reset`; `ERROR ... imu DEGRADED, fusion off` |
| Ring overflow | Analyzer stalled, ring full | `head - tail == slots` in producer | Drop newest, increment `drops`; analyzer sees the seq break and marks that window invalid | `ERROR sampler rf_ring full drops=3 seq=18202..18204` |
| sampler process | Crash, hang | `waitpid` for crash; unchanged heartbeat counter for 3 s for hang | SIGKILL if hung; restart with backoff 0.5, 1, 2 ... 30 s (reset after 60 s stable); analyzer sees the epoch change and discards its window state | `ERROR supervisor sampler pid=812 died sig=9`; `INFO supervisor sampler restart#2 backoff=1.0s`; `WARN analyzer epoch 3->4, window reset` |
| analyzer process | Crash, hang, RSS leak | Same as above; RSS > 64 MiB from heartbeat | Restart; alerter, receiving nothing for 3 s, emits a fault chirp (never a threat alarm) | `ERROR supervisor analyzer rss=71MiB > limit, restart`; `WARN alerter no analyzer 3s -> fault chirp` |
| alerter / PWM sysfs | `write` to `/sys/class/pwm` fails; process dies | No ack on UDS within 1 s; `waitpid` | Restart; analyzer logs the alert as undelivered and re-sends on reconnect | `ERROR analyzer alert#41 undelivered (no ack 1.0s)` |
| Storage (SD) | Disk full, write error, SD wear-out | `write`/`fdatasync` error; free space < 5% | Delete the oldest segment and retry; if still failing, continue with detection and alerting with logging disabled (detection never depends on storage) | `ERROR log write errno=28 -> pruned seg-0007`; `ERROR log disabled, detection continues` |
| Power loss mid-write | Torn final record | CRC scan of the last segment on boot | Truncate at first bad CRC; start a new segment | `WARN log seg-0031 recovered ok=51234 truncated=21B (unclean shutdown)` |
| supervisor / whole Pi | Supervisor hang, kernel hang | systemd `Restart=always`; `/dev/watchdog` 15 s hardware timeout | Restart the service, or reboot the Pi | `INFO supervisor boot prev=unclean` (sentinel file left from last run) |
| Clock | No RTC, no NTP offline | Wall-time jump vs. monotonic at boot | Keep monotonic time as the truth; wall time is only for display | `WARN clock wall=1970-01-01 (no RTC, no NTP)` |

## 4. Storage and data

| Stream | What | Rate | Format | Retention |
|---|---|---|---|---|
| Feature log | One record per 100 ms window: seq, t_ms, per-sector {mean, p95, duty, slope} as s16, IMU {step energy, yaw rate}, state, flags | 10 Hz x 32 B = 320 B/s = 27.6 MB/day (55 MB for the 48 h soak) | Binary, little-endian, trailing CRC-16 | 16 MiB segments, 256 MiB cap, oldest deleted first (about 9 days) |
| Event log | State changes, alerts, faults | rare, 64 B | Same segment format, `fdatasync` immediately | Same cap |
| Alert evidence | On ALERT, a dump of the last 30 s of raw RF bursts (300 x 544 B = 163 kB) | per alert | Binary file | Last 50 dumps (8 MB) |
| Text log | Startup, faults, hourly heartbeat (process liveness, RSS, cumulative sample/drop/restart counts) | about 1 line per event + 1/h | Text, `O_APPEND`, one `write` per line | 8 MiB x 8 rotation |

Raw IMU and raw RF bursts are not stored continuously (60 GB for 48 h of RF at full rate would not be sensible); the rings hold them for seconds, and the features are what persist.

**Power-loss story.** Segments are append-only and never modified in place. The writer batches 10 records into one `write()` per second followed by `fdatasync()`, so a power cut loses at most the last second of features. Events are synced immediately, and a new segment's directory entry is synced on creation. On boot, the log writer scans only the last segment, verifies each CRC, truncates at the first bad record, and logs how many bytes it cut. This is tested with 20 real power pulls (section 6). Limit: we trust the SD card's own write ordering; a card that lies about flush completion would defeat this and we cannot detect that.

## 5. Constraints and substitutions

| Ideal | Actually using | What the gap costs |
|---|---|---|
| Test against a real combat FPV drone flown toward the device over 800 m | A bench analog VTX (25 mW and up) with SMA attenuators at a fixed 3 m; "range" is inferred from attenuation (free-space equivalence) | Range numbers are equivalents, not flight results. Multipath, body attenuation and urban clutter are untested until the field phase. Claim narrowed to "detects a VTX at the power level equivalent to X m free-space". |
| Spectrum analyzer or SDR to tell Wi-Fi from FPV by waveform | One broadband log-power detector (LTC5582) per sector | No modulation information at all. Wi-Fi rejection rests on duty cycle, trend, and front/rear ratio alone, which is not yet designed and may not be enough. Digital links (DJI/Walksnail) need one borrowed-link test. |
| A real drone approaching during the 48 h soak | Live sensors on ambient Wi-Fi, plus scripted bench VTX bursts | The soak proves survivability and false-alarm rate, not detection of a real attacker. Scripted bursts are labeled `SYNTH` in the log. |
| Detector sampled at 500 ksps (the Pico's ADC) | MCP3008 over SPI (10-bit, about 28 ksps per channel at 3.3 V, to be confirmed against its datasheet; not yet purchased) | Packet gaps shorter than about 36 µs are invisible on the Pi 4. Resolution is about 0.1 dB per LSB against the LTC5582's 31 mV/dB, which is adequate. Fallback if the part is late: stream the Pico's ADC to the Pi over UART. |
| 4 antennas (gapless 360 degrees) | 2 patches, front and rear | A drone approaching from directly left or right is the documented weak point. Bearing is front/back only, and with no magnetometer, relative to the wearer. |
| 915 MHz control-uplink sensor | Dropped | Less corroboration for weak 5.8 GHz readings; the IMU takes over part of that role. |
| All development on live hardware | Detection tuning on recorded streams replayed through the real pipeline | Anything replayed or synthesized is labeled `REPLAY` or `SYNTH` in logs, the report, and the demo. The soak and the demo run live. |
| RF boards in hand and verified | Ordered 2026-10-13 (JLCPCB order XZ2026101401469); bench bring-up per `TESTING.md` Phase 0 is not yet recorded | Until bring-up passes, the RF half of the pipeline is untested. The IMU is the only sensor verified so far (0 I2C errors over about 30 s with the motor running). |
| Custom LTC5582 sector boards for the soak and demo | **Fallback** if they are late (JLCPCB estimate on 2026-11-26: dispatch Dec 3): two off-the-shelf AD8317 modules, `PARTS.md` | No LNA or filter, so far shorter range (estimate about 10 m or less at 25 mW) and more interference. Output is inverted, so conversion and thresholds must be redone. Untested. |

**Platform note.** The course handout lists Linux Pis; the Pico W was approved verbally ("any Raspberry Pi") but not in writing. M2 planned for the graded mechanisms to live on the Pi 4 and the Pico to stay a MicroPython prototype. The final device is the Pico W running C firmware; see §9.1.

## 6. Evaluation plan

| # | Measurement | Method | Target |
|---|---|---|---|
| 1 | Sampler drops | Sequence accounting on both rings, 1 h with `stress-ng --cpu 4`, then the whole soak | 0 drops, 0 sequence gaps |
| 2 | Burst-start jitter (idle vs. loaded) | Compare `CLOCK_MONOTONIC` burst timestamps to the 100 ms grid, 1 h each | p99 < 5 ms idle, < 20 ms loaded; report the SCHED_FIFO comparison only if loaded misses the target |
| 3 | Sample-to-analysis latency | Timestamp at ring write vs. at feature emit | p99 < 50 ms idle, < 150 ms loaded |
| 4 | Signal-to-alert latency | Attenuator step to a level above threshold; GPIO18 edge captured on a logic analyzer or second Pi | median < 3.3 s, p99 < 3.5 s (3 s confirm window + processing); leaves at least 16 s of the 20 s budget |
| 5 | Detection | Labeled approach profiles using a programmable attenuator, plus labeled turn-in-place trials for the IMU rules | True-positive rate >= 90% at the 800 m-equivalent level for a 500 mW VTX (link budget says 0 dB margin, so this may fail; the measured shortfall in dB is reported either way) |
| 6 | False alarms | 24 h ambient recording at 2 locations replayed through the pipeline (`REPLAY`), then live during the soak | <= 1 false ALERT per hour replayed; 0 per 24 h live in a quiet location |
| 7 | Resources | `/proc/<pid>/stat` and `status` sampled in the heartbeat for each process | sampler < 15% of one core, analyzer < 10%, alerter < 2%; RSS growth < 1 MiB over 48 h |
| 8 | Storage crash consistency | Pull power 20 times during writes; boot, compare against the last synced seq | 20/20 recover; at most 10 feature records lost per cut; 0 corrupt records accepted; recovery < 2 s |
| 9 | Fault injection | One run per row in section 3: kill -9 each child, unplug each sensor for 10 min, fill the disk, pull power | Detection <= 3 s; sampler restart <= 5 s; other processes keep running; every row's log line appears as predicted |
| 10 | 48 h soak | Live sensors, hourly heartbeat, one `kill -9 sampler` and one 10 min sensor unplug mid-run | 0 unplanned restarts, orderly end state |

## 7. Ownership map

| Subsystem | Owner |
|---|---|
| Hardware: RF sector PCB design, perfboard carrier, wiring, actuator and sensor bring-up tests | Robert and Alex, jointly |
| Pico W firmware (`firmware/pico/`): ADC/DMA capture, IMU driver, detection, fusion, alerting, flash log, soak tooling, host test suite | Robert |
| Pi port of the firmware (location pending Alex) | Alex |
| Cross-review | Robert inspected Alex's perfboard soldering and found the RF power and ground lines swapped onto the opposite buses; it was fixed and the RF board then worked. Alex reviewed Robert's KiCad RF board layout and found traces that did not connect properly to their components; Robert fixed them before the board was sent to fabrication. |

M2 listed a different split as "a proposal, not yet agreed". The split above is the one that actually happened.

## 8. AI-use plan

**Claude Code is used for:** planning (supervisor restart policy, ring memory ordering, crash-consistency argument, written before code); explaining unfamiliar APIs (`spidev`, `epoll`, `fdatasync` semantics); fresh-context reviews of each milestone's diffs; generating labeled test fixtures and replay streams; reviewing KiCad/PCB work against datasheets.

**Not used for:** anything that runs on the Pi at runtime. The detection thresholds, fusion rules and state machine are fit on our own recorded data and written by hand; the ring, supervisor and log recovery code is written by the partner who owns it, who must be able to explain every line. Hardware claims are checked against measurements and datasheets, not the agent's assertions.

**How the repo shows the product makes no model or cloud calls:**
- The product tree (`src/`, `firmware/`) contains no network client of any kind. The only socket is `AF_UNIX`.
- `tools/check_no_network.sh` (to be written) fails if `src/` mentions `AF_INET`, `curl`, `http`, `anthropic` or `openai`, or if the built binaries link `libcurl` or `libssl` (checked with `ldd`). Today `firmware/` has no `network`, `socket`, or request-library imports; this is already true of the existing Pico scripts.
- The soak runs with the network interface down (`ip link set eth0 down`, Wi-Fi blocked with `rfkill`), and the soak log records that state at startup. `strace -f -e trace=network` on the running system, captured once, shows only `AF_UNIX`.
- `CLAUDE.md` states the no-runtime-model rule, and `PROMPTLOG.md` (to be started) records the prompts and decisions per partner. Transcripts are copied out at every milestone.

## 9. Changelog: what the M2 version got wrong

Each entry gives what M2 planned, what was built, why it changed, and what the change costs.

### 9.1 Platform
- **M2:** Pi 4 multi-process C daemon is the graded product. Pico W is a MicroPython side prototype.
- **Built:** The device firmware is bare-metal C17 on the Pico W (pico-sdk, one core). Alex is porting it to the Pi.
- **Why:** Each partner needed their own prototype. Robert kept the Pico and gave Alex the Pi 4, since the Pi seemed easier for someone new to Raspberry Pis. Over the semester the Pico became the main device: the bring-up test scripts were easier to port to it, and its size fits the pocket-carry idea better than a Pi 4. The Pico code plan started in MicroPython because the language requirement was misread. The handout requires C for the systems core, so it was written in C.
- **Cost:** There is no Linux on the Pico, so it can't run separate processes. A multi-process design would have allowed a more complex system, with faults isolated per process and more detailed reporting. The Pico also has no filesystem (so no `fsync`), no RSS to report and no wall clock. Sections 9.4–9.6 cover what replaced each one. Switching from MicroPython to C itself cost little, since C was the more familiar language.

### 9.2 RF sampling
- **M2:** MCP3008 over SPI, 10 bursts/s of 128 conversions, with a known blind spot for gaps under about 36 µs.
- **Built:** The Pico's internal 12-bit ADC sampling both sectors continuously (round-robin, 2 × 250 ksps), with DMA into two 10 ms ping-pong buffers.
- **Why:** There wasn't time to buy and integrate an MCP3008, and the Pico's built-in ADC was already on the board. It also turned out to be the better choice. It samples at 500 ksps total (250 ksps per sector), compared with about 28 ksps per channel for the MCP3008, which makes the short gaps between Wi-Fi packets visible. An FPV video link transmits continuously, while Wi-Fi in the same 5.8 GHz band is bursty, so the fraction of time the signal is off is one of the main ways the detector tells them apart.
- **Cost:** The soak logs show unexplained "railed" faults. At many power-ons, the front or back sector reads 4000 counts or more for about 3–10 s, then recovers. Once, about 65 min into a run, the front sector railed for 223 s (t=3,910,904 to 4,134,104 ms) with no transmitter nearby, and detection ran on the back sector only during that time. The cause has not been found. The Pi has no analog inputs, so the Pi port needs an external ADC, which brings back the MCP3008 problem.

### 9.3 Mechanism F: no-drop sampling
- **M2:** Lock-free SPSC rings in shared memory with per-record sequence numbers. When the ring is full the producer drops the newest record and counts it.
- **Built:** The DMA keeps writing; loss cannot be prevented, only detected.
  - `blocks_take` compares the DMA completion count with the consumed count. A lapped block is counted as `lost`.
  - An ADC FIFO overflow is counted and restarts the ADC.
  - Either one discards the whole 100 ms window, so the detector never sees a window with a hole in it.
  - The counts go into the STATUS heartbeat.
- **Why:** Every 100 ms window has to cover exactly 10 back-to-back blocks. The gap fraction, the mean and the 5 s slope all assume evenly spaced, continuous samples. A window with a hole in it would show a dip that looks like the signal fading, which is the false trend this mechanism exists to prevent. So a window with any lost block is thrown away rather than repaired.
- **Cost:** A discarded window clears the slope history, so the "approaching" rule is blind for 5 s while it refills. The "strong" rule works again on the next window.
- **Evidence:**
  - ADC FIFO overflows: 0 in every soak dump.
  - One loss: 90 blocks (0.9 s) at boot 70, worst loop time 912 ms (`soak_dump_2026-12-08d.txt`, line 190). It was caused by dumping the log over USB right after plugging the device into the computer. The dump runs inside the main loop, so detection pauses while it prints.
  - The loss was detected, counted and logged in the next STATUS entry, not hidden.
  - The window log already holds 13,959 of its 32,768 slots, so dump time, and the gap it causes, grow as the log fills.

### 9.4 Mechanism E: supervision
- **M2:** Supervisor process with fork/exec, waitpid, heartbeat-based SIGKILL, restart backoff, systemd and `/dev/watchdog`.
- **Built (Pico):** One main loop with a 2 s hardware watchdog. After a reset, the boot entry records `reason=watchdog`. I2C timeouts keep an unplugged sensor from hanging the loop.
- **Why:** The Pico has no operating system, so there are no processes to supervise. The hardware watchdog covers the failure a supervisor exists for: the main loop hanging. The 2 s timeout is a round number well above the longest normal stall (a normal loop pass is at most about 4.3 ms; the longest real stall was a 0.9 s USB dump, which feeds the watchdog as it runs). It was not tuned further.
- **Cost:** A watchdog catches a loop that stops, not one that keeps running but has stopped working correctly. A supervisor could check more than liveness.
- **Evidence:** One watchdog reset in the logs (boot 20, `rehearsal_dump_2026-12-07.txt`, line 58). The cause has not been identified. The system rebooted and logged the reason as designed.
- **Open:** Pending Alex: whether the Pi port has a supervisor process or relies on a watchdog.

### 9.5 Mechanism D: storage
- **M2:** Segment files, 10 records per `write()` plus `fdatasync()`, truncate at the first bad CRC on boot, delete the oldest segment when full.
- **Built:**
  - Two append-only raw flash areas: 128 KB of events (4,096 slots) and 1 MB of windows (32,768 slots).
  - 32-byte slots, each with a CRC-16, one flash page program per entry, no batching.
  - On boot, the write position is the first fully erased slot.
  - A torn slot cannot be rewritten, so it stays and is reported as `# DAMAGED` when the log is dumped.
  - When an area fills, new entries are dropped.
  - ERASE runs through a watchdog reboot, so it happens before DMA and the watchdog start.
- **Why:** The device loses power whenever it is unplugged, including every time it is moved from the wall outlet to a computer to dump the log. Entries batched in RAM would be lost on each unplug. Writing each entry to flash immediately means an unplug loses nothing that was already logged.
- **Cost:** When the log area is full, new entries are dropped and nothing records that it happened. Reusing old slots would mean erasing flash while the device is running, and an erase pauses sampling.

### 9.6 What is logged
- **M2:** A continuous 10 Hz feature log, raw-burst dumps on each alert, and a text log with RSS in the heartbeat.
- **Built:**
  - Window records only for 10 s after an alert starts and while walking.
  - Event entries: tier changes, RF sector fault and recovery, IMU calibrated, lost and back.
  - A STATUS entry every hour: blocks, lost, overflows, worst loop time.
  - A boot entry with boot number and reason.
  - USB text output; no RSS (nothing is allocated at runtime).
- **Why:** Logging every window at 10 Hz would fill the 1 MB window area in under an hour. Records are kept where they are needed for tuning. The 10 s after an alert starts shows whether the alert was a true or false positive. Walking records capture how nearby 5.8 GHz Wi-Fi sources look while the wearer moves, which is the data the walking rules are calibrated on.
- **Cost:** The signal from before an alert is not saved. That is the part that would show whether the alert came from a short burst from a nearby 5.8 GHz device or from something else.

### 9.7 Detection and fusion
- **M2:** Rules (a) front/rear power swapping in step with a turn means a fixed source; (b) slope corrected for step jitter; (c) duty plus slope plus a 3 s confirm. Wi-Fi rejection "not designed yet".
- **Built:**
  - (c) as planned, using gap‰ with two gates: strict for strong signals, loose for approaching ones.
  - Added a slow baseline, a quiet level (5th percentile), an adaptive "wobble" threshold, a miss penalty, alert tiers 1–3, and silencing of steady signals.
  - (a) became: an alert within 8 s of a 45° turn drops to tier 1 unless it is 3 dB above the strongest level in the 30 s before the turn.
  - (b) became: while walking, an alert drops to tier 1 unless it is rising at least 1 dB/s.
- **Why:** A strict front/back ratio was not reliable because of interference between the two boards, so the IMU took over the job of recognising a fixed source such as a mounted router. The baseline, quiet level and wobble threshold were added because real signals are never clean: Wi-Fi bursts and slow drift had to be tolerated without raising alerts.
- **Cost:**
  - A drone that waits in place still transmits video, so it is detected. But a steady signal that never rises gets 10 s of tier 1 buzzing and is then silenced until it is 3 dB stronger.
  - A real drone that appears within 8 s after the wearer turns, or while the wearer walks, is held at tier 1 unless it is 3 dB above the pre-turn level or rising at least 1 dB/s.

### 9.8 Failure handling (replaces the §3 table where they differ)
- **RF:** M2 planned "variance under 2 LSB for 5 bursts". Built: mean < 400 (low), ≥ 4000 (railed), or no spread (flat), 5 windows to fail, 20 windows to recover. The log line is `# EVENT t=… rf-front=<reason>`.
- **IMU:** As planned (3 errors → reset, 5 s → lost, confirm window doubles, fusion off). Added: a frozen-sensor check. Differs from M2: nothing is logged at the reset, only at lost and back.
- **Fault chirp:** As planned (3 chirps, repeated every 10 min). Added: suppressed while a tier 2–3 alert is sounding.
- **Process rows (sampler, analyzer, alerter, supervisor):** don't apply on the Pico. Pending Alex for the Pi port.
- **Clock:** milliseconds since boot only; there is no wall time.

### 9.9 Hardware substitutions
- **RF boards:** The custom LTC5582 sector boards were built and fitted, two per prototype. The AD8317 fallback was not needed.
- **Carrier:** One soldered perfboard carrier holds the beeper and motor drivers and the connections to both RF boards, as planned.
- **Power:** M2 planned a 1200 mAh LiPo with a USB-C charger for pocket carry. No battery is fitted; the device runs from USB power (a wall adapter or a computer). Cost: the prototype is not yet portable, so the pocket-carry use case is untested, and moving it between power sources reboots it.

### 9.10 Evaluation plan
- **M2:** `stress-ng`, `CLOCK_MONOTONIC` jitter, `/proc` RSS, `kill -9`, `strace` fdatasync counts.
- **Built:** Measured with the device's own counters and logs instead: blocks lost and ADC overflows, worst loop time against the 10 ms budget, the RF and IMU fault events from the soak runs, and the host replay and scenario tests. Method and results are in EVALUATION.md.

### 9.11 No-network proof
- **M2:** `tools/check_no_network.sh` (never written); "only socket is AF_UNIX".
- **Built:** The Pico firmware links no network code at all; the Wi-Fi driver (`cyw43`) is absent from `CMakeLists.txt`. Pending Alex for the Pi port.
