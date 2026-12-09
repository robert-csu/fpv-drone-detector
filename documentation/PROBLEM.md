# Problem memo: FPV Drone Detector

## The user

A civilian living in a front-line town in Ukraine, where short-range attack drones operate near homes, markets and roads. The person has no military training and no money for military equipment. They need to know a drone is coming while there is still time to get indoors or behind cover.

## The problem

Russian forces use small first-person-view (FPV) drones against civilians. The UN Human Rights Monitoring Mission in Ukraine reports that short-range drones have become a leading cause of civilian death and injury, with more than 3,000 civilian casualties documented from February 2022 to April 2025 ([UN report, July 2025](https://ukraine.un.org/en/node/298136); [Kyiv Independent summary](https://kyivindependent.com/relentless-drone-strikes-cause-over-3-000-civilian-casualties-in-ukraine-un-reports)). In Kherson, Human Rights Watch documents drone attacks on civilians, and cites the Kherson city council's count of at least 30 civilians killed and 483 injured between May and December 2024 ([HRW, "Hunted From Above"](https://www.hrw.org/report/2025/06/03/hunted-from-above/russias-use-of-drones-to-attack-civilians-in-kherson-ukraine)). Ukraine's Prosecutor General's Office reports 967 civilians killed by short-range drones, as reported by [Censor.net](https://censor.net/en/news/4016870/russian-fpv-drone-attacks-kill-967-civilians). The device is sized for a drone in its attack dive at about 40 m/s, which leaves only seconds to react.

## Why a device

The 3 a.m. test: a civilian cannot watch the sky all day. The detector must be awake on its own, in a pocket.

A phone cannot do this. Its radio transmits in the same 5 GHz band, and it has no way to measure the raw energy across the 5.8 GHz band where a drone's video link sits. Commercial drone detectors exist, but they cost $300 or more and are bulky, with antennas sticking out. This device is meant to be pocket-sized and cheap enough for civilians. Its limit is that it only sees drones that transmit a radio video link. Fibre-optic FPV drones carry no such signal, and this design cannot detect them.

## The sensors

Two sensors that cooperate. A 5.8 GHz receiver (two sectors, front and back) senses the energy of the drone's own video link. An accelerometer and gyroscope (IMU) on the wearer tells the detector whether a change in RF power came from the drone or from the wearer turning or walking. The detector raises a high-priority alert only when the RF signal rises in a way the wearer's own motion does not explain.

## The mechanisms

- **Mechanism F, a high-rate sampling pipeline with no silent drops.** The 5.8 GHz signal must be sampled continuously, because confirming an approach takes about 3 s and a silently lost sample can mean a late or missed warning.
- **Mechanism E, a multi-process design with a supervisor.** A device for civilians that is silently dead is worse than no device. Separate samplers, an analyzer and an alerter, watched by a supervisor, keep one crash from stopping detection.

(As built on the Pico, E became a single loop with a 2 s hardware watchdog. See `DESIGN.md` section 9.)

## The risk

Ambient Wi-Fi false alarms. The detector measures total energy in the 5.8 GHz band and cannot tell a continuous strong Wi-Fi source (a router, a laptop or a phone) from a drone video link. Too many false alarms and the wearer stops trusting the device. Too few detections and it fails the one job it has. The live soak confirmed this risk (`EVALUATION.md` section 4).
