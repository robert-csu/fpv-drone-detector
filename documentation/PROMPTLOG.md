# PROMPTLOG:

## 1. Rejected diff: "undo everything you just did" (Nov 23, 12:22 pm)

**Prompt.** I asked the agent to break the firmware into sprints, each with its own test-first (TDD) section, and then said "okay now help me write Sprint 0".

**What the agent did.** It wrote the sprint plan and then, instead of walking me through Sprint 0, created the whole sprint on its own: a test harness, a stub `detect.c`, `replay.c`, a Makefile and `run_all_tests.sh`. It ran the red and green runs itself. I interrupted it when it tried to edit `run_all_tests.sh` again.

**My response.** "woah woah woah, stop, I said you are going to help me write it, not you, undo everything you just did."

**Outcome.** The agent listed what it had created, checked `git status` so it would not touch my files, deleted its files and reverted its 4-line `.gitignore` edit. It left my `actuator_tests/` folder alone. It then restarted Sprint 0 as a guided Step 1: "You write the code, and I'll review it when you paste it or tell me it's ready."

**Why it matters.** This set the working rule for the rest of the project. The firmware is my code, and the agent explains, reviews and runs tests. The agent saved that rule to its memory the next day. My own code is what I defend, so I could not let the agent write it.

## 2. Judgment call: no new hardware, no buttons, learn the steady sources away (Nov 24, 2:29 pm)

**Situation.** A strong continuous 5.8 GHz source near the wearer (a camera or router) looks like a drone to an energy detector. I had pasted a risk: "Learn it away ... Risk: a hovering drone gets learned and ignored, which is the threat you built this for."

**What the agent offered.** It kept learn-away but made it conditional on how the signal arrived, and listed other ways to tell a camera from a drone. Three needed extra hardware or a button: a polarization ratio, spectral tilt and a mute button. The agent also said plainly that "a hovering drone near a camera of similar strength is indistinguishable from the camera. That's physics, not a design flaw."

**My decision.** "I am not adding extra hardware or buttons." That removed those three options. I kept four decisions: software only, learn away static strong sources, a duty gate on both rules, and a quiet alert while learning.

**Cost I accepted.** A drone that hovers in front of a steady source can be missed. I decided a device with no buttons that works untouched in a pocket was worth more than a mute button, and I wrote the limitation into DESIGN.md.

**What happened next.** The next day's plan (episode 3) replaced the time-based learn-away with tiers: a short low-tier buzz first, then silence until the signal is 3 dB stronger. The no-hardware, no-buttons decision stayed.

## 3. Revised plan: simulate, find the model was wrong, change the plan (Nov 25, 11:37 am to 12:20 pm)

**Starting plan.** After I set the alert tiers, the agent listed which of my scenarios the current detector got wrong. For D8 (a drone dive near a camera) it said the dive "only gets stronger than the camera in about the last 113 m, which is 2.8 s" and warned to "expect a few seconds of warning at best."

**My question.** "why cant it be like the wifi is static so ignore that background 5.8Gz signal and just target the diving drone"

**What changed.** The agent answered "your question shows my 2.8 s was too pessimistic." Its simulation kept the stronger of two signals and threw the other away, but real RF power adds. It rebuilt the model and ran two ideas on scratch copies of my code, without touching `core/`:
- **Quiet level:** use the 5th percentile of each window, the level between Wi-Fi bursts. Warning on a dive near a busy router went from 3.7–12.7 s to 16.1 s.
- **Small rise:** a rule for a steady camera. D8 went from 0.1 s to 6.8 s.

**My pushback, twice.** I asked why not use both, and the agent tested them together with no new ambient alert. Later I wrote that I was "consurned witht the fact that multiple results came back worse through the 3 different dives." The agent traced it to a wobble margin of 4× that it had never tuned, and changed it to a 1 s average with a 3× margin. After that "no dive gets less warning than with today's detector."

**The gate.** I asked "what gate % is appropriate: is 80% to loose and 95% to tight". The agent first said 80%, then swept 60–95% in simulation and told me "Use 75%, not the 80% I suggested earlier": with irregular bursts only 75% caught my 80%-duty dive (D5) in all 20 runs. It also said it found no published measurement of digital FPV video duty cycle, so 75% rests on my D5 decision, not on data.

**Outcome.** SPRINTS.md was rewritten: tests that add signal powers (4b), the quiet level (4c), the 75% gate for the rising rule (4d), then tiers, then the IMU turn rule.

**Caveat.** Every number in this episode comes from a model the agent wrote, not from a measurement. The live soak later showed the weak spot: a strong, continuous nearby 5.8 GHz source still raises tier 3 (EVALUATION.md §4, seven alerts in 13 h).

## 4. Hardware debugging loop: the AD8317 reads 0 V, and the agent's guess was wrong (Dec 3, 3:49 pm to 4:59 pm)

**Setup.** I soldered a wire to the AD8317 module's output and read the voltage with a Klein MM325 multimeter. I got 5.11 V on the supply pad, and 0.00 V on the output.

**Agent's first claim.** Vset was open and "the AD8317 needs Vset connected to Vout for normal measurement mode". It told me to bridge J2, a two-hole jumper next to the output, and later said "probably" that J2 connects Vset to Vout. It admitted: "I'm inferring that from the board's layout, not confirming it."

**My response.** "do research on the boards layout before assuming shit," and then "I am not soldering/unsoldering stuff until u know for sure how it is supposed to work." The agent searched and confirmed only that the datasheet's evaluation board ties Vset to Vout through R2.

**The evidence.** I read out the meter. A second, new module read the same, so one soldering mistake was unlikely:
- the Vout wire to ground: **0.00 kΩ**; the Vout wire to Vset: **OL**
- the J2 bridge to the outer pins: **0.00**; to the center pin: **OL**
- Vset to ground and to the J2 bridge: **0.49** (about 490 Ω)

**What changed.** The agent said "I'm dropping my earlier assumptions", and that it had told me to bridge J2 "on the assumption it linked Vset to Vout, and the measurements show that assumption was wrong. I'm sorry." After I sent photos, its next hypothesis was that my wire sat on the open end of the SMA jack, touching both the center contact and the shell. That shorts the output to ground, which fits every reading on both modules. It reversed the J2 conclusion too: with the output shorted, the Vset readings were unreliable. It asked permission before telling me to heat anything.

**Outcome.** The session ends on that hypothesis. I did not push the debugging further. I waited until the custom boards arrived (Dec 5) and used those instead.

**Lesson.** The agent reasoned confidently about a board it had never seen and gave me soldering steps from that guess. Only the meter caught it. After this I pasted each reading before asking for the next step.

## 5. Reviewing my partner's work: Alex's perfboard wiring (Dec 6, 2:40 pm to 5:40 pm)

**Situation.** Alex had soldered the RF board's power and ground wires to the perfboard. I was bringing up the first RF board with the agent.

**What I questioned.** After a clean check with the power off (no beep, OL, no short), the readings with the Pico powered made no sense. The perfboard's PWR line floated between 0.5 and 1.5 V instead of reading about 5 V.

**What the agent said, and it was wrong.** It first said a negative reading meant the meter was in voltage mode, then that resistance checks with USB plugged in "don't tell you anything", and then that the black probe was probably not on a ground pin. We measured the Pico: pin 40 (VBUS) **5.11 V** and pin 39 (VSYS) **4.92 V**, so the Pico was fine.

**The answer.** I looked at the board myself and told it: "we put the power line on the gnd bus." Alex had soldered power to the ground bus and ground to the power bus. Alex's own soldering was the problem, not a jumper.

**What changed.** We fixed the buses. The agent moved the jumpers to the right Pico pins, and the perfboard then read **4.84 V**. The front RF board then worked: a 5-minute run on the live log was fine, and I moved my phone around near the sensor while it recorded.

**Cross-review in the other direction.** Alex reviewed my KiCad board and found traces that did not connect to their parts. I fixed them before the order went to the fab (DESIGN.md §7).

## 6. Judgment call: a compile-time silent build (Dec 6, 6:46 pm)

**Situation.** I wanted the 48-hour soak to run while I was in lectures and stores, with all the alerts logged but no sound. I wrote: "I want it to log the chirps and buzzes but not actually do them because a faulty beep could go off in lecture."

**Options.** A USB command to switch it off, or a build flag. The agent recommended the flag `FPV_SILENT`, giving two reasons:
- A USB toggle resets on reboot, and my soak deliberately includes a power-off, so the device would come back loud in the middle of a lecture. "A silent build can't forget."
- The cut belongs in `app_outputs`, not `main.c`. `app_outputs` also sets `motor_on`, which the IMU uses to ignore motor vibration. Silencing only in `main.c` would make the IMU logic think the motor was buzzing when it was not.

**My decision.** I took the flag and wrote the change myself. The agent reviewed it: the outputs are cut in `app_outputs` (`core/app.c:139`) unless a test tier is on, and the default is OFF.

**Cost.** The soaked build and the demo build are different binaries. I merged the silent branch into main on Dec 8 so one source builds both, and the final run uses the normal build.

