# ghost-beam

A camera-free doorway sensor. Two ESP32 boards sit on either side of a doorway and exchange Wi-Fi packets 100 times a second. A person walking through changes the radio channel between them; the receiving board sees the change in Wi-Fi Channel State Information (CSI), flashes an LED and, when armed, sends a phone notification through [ntfy](https://ntfy.sh). No camera, no microphone, nothing worn.

![A person walks through the doorway between node-a and node-b; the signal score jumps over the alarm line, node-b's LED flashes and the phone shows a Doorway crossing alert](docs/ghost-beam.gif)

```
        wall                       wall
   ┌────────┐                   ┌────────┐
   │ node-a │ ))) beacons ))) → │ node-b │──── Wi-Fi ──→ router ──→ ntfy ──→ phone
   └────────┘   100 per second  └────────┘
        0.8 – 2 m apart, waist height; a person crossing changes the CSI node-b measures
```

Written in C on ESP-IDF v5.4.1 as a learning project.

## Hardware

| Part | Notes |
|---|---|
| 2 × ESP32-WROOM-32 dev boards | any board with a USB-serial chip and BOOT/EN buttons |
| status LED | GPIO2 (the on-board LED on most dev boards) |
| arm/disarm button | GPIO0, the BOOT button |
| USB power for each board | a phone charger is enough |

## How it works

1. node-a sends a 12-byte ESP-NOW beacon to node-b every 10 ms, at HT20 MCS0 so each packet carries an OFDM training field (L-LTF).
2. node-b's Wi-Fi driver reports the CSI of each beacon: 64 subcarrier amplitudes; 51 usable ones are kept.
3. After a reset node-b calibrates: it waits for 10 steady seconds and learns the empty doorway's amplitude shape and its normal frame-to-frame noise.
4. Each frame's score is its distance from that shape in noise units, smoothed; 3 frames above 3.0 is a crossing, 30 s above is an obstruction, 2 s without frames is a lost link.
5. Arming and the alert policy decide which events become phone notices; the baseline slowly follows the room while nothing is happening.

## Why Wi-Fi and not an IR beam?

For "did someone walk through this one doorway", an infrared break-beam is simpler, cheaper and more reliable. ghost-beam is about what a beam can't do.

| | IR break-beam / laser tripwire | PIR (passive infrared) | Wi-Fi CSI (ghost-beam) |
|---|---|---|---|
| Detects a crossing | very reliably | motion only, no line or direction | yes, after calibration |
| What it senses | one thin line | a warm body moving in view | the whole space between the boards |
| Needs a clear line of sight | yes, and precise aiming | yes | no: works through cloth, plastic, thin walls |
| Easy to beat | step over or duck under; a bump misaligns it | move slowly, or stand behind glass | hard: you would have to avoid the whole space |
| Can be hidden | no (an IR emitter shows up on phone cameras) | no | yes, inside boxes or behind panels |
| Sunlight, heat | sunlight can blind it | heaters and sun cause false alarms | not affected |
| Cost and complexity | lowest | low | higher: calibration and signal processing |
| Can grow into | nothing more | rough room occupancy | room presence and activity (research) |

UV is not an option: it is harmful at useful power, and daylight swamps it.

So: for a shop-door chime, use an IR beam. ghost-beam is for learning Wi-Fi sensing: no line of sight, hidden, hard to dodge, and it uses the same radio that sends the alerts. Its payoff is the next step, from one doorway to a whole room. One option not built: an IR beam on node-b as a second opinion, or as ground truth for tuning the Wi-Fi detector.

## Layout

| Path | What it is |
|---|---|
| `main/` | firmware entry point; `node_a.c` (beacon sender) and `node_b.c` (CSI sensor) |
| `components/gb_core/` | portable detection logic, no ESP-IDF includes, unit-tested on the PC |
| `tests/host/` | host unit tests (gcc + CMake + [Unity](https://github.com/ThrowTheSwitch/Unity), a git submodule) |
| `hil/` | hardware-in-the-loop tests run on the test rig |
| `tools/idf.ps1` | build/flash wrapper for Windows |
| `.github/workflows/ci.yml` | CI: build + host tests on GitHub, then HIL tests on the rig |

One project builds two roles. The role is picked at build time (`GB_ROLE=node-a` or `node-b`); each role gets its own build folder and `sdkconfig`.

## Build and flash (Windows)

Needs ESP-IDF v5.4.1 installed in `C:\Espressif`.

```powershell
powershell -File tools/idf.ps1 -Role node-a build
powershell -File tools/idf.ps1 -Role node-b build
powershell -File tools/idf.ps1 -Role node-a -Port COM5 flash monitor
```

The wrapper sets up ESP-IDF, so it also works from Git Bash. The serial console runs at **921600 baud** (node-b prints about 32 KB/s of CSI lines); `idf.py monitor` picks that up by itself, and the chip's first ROM boot lines (always 115200) look garbled, which is normal.

node-b prints one detector line per received beacon, `CSV,det,<t_ms>,<seq>,<rssi>,<score>,<rssi_drop>,<state>,<armed>`, and `event: <name>` log lines (`CALIBRATION_DONE`, `CROSSING`, `OBSTRUCTION`, `LINK_LOST`, ...). After a reset it calibrates: it waits until the doorway has been steady for 10 s (LED blinking at 1 Hz), then the LED goes off and crossings flash it for half a second.

| LED | Meaning |
|---|---|
| off | watching, nothing happening |
| 1 Hz blink | calibrating |
| solid 0.5 s | crossing |
| fast blink | something has stood in the doorway for 30 s |
| double blink | no beacons from node-a |

Capture and plot (captures go in the untracked `bench/` folder):

```powershell
pip install -r tools/requirements.txt
python tools/capture.py COM6 180 bench/cross-20.csv
python tools/plot.py bench/cross-20.csv          # writes bench/cross-20.png
```

Test commands (typed into node-b's console, used by the rig; `CONFIG_GB_TEST_HOOKS`, on by default, off in the deploy build):

| Command | Effect |
|---|---|
| `test raw on` / `test raw off` | also print `CSV,raw,<t_ms>,<seq>,<rssi>,<amp0>,...,<amp63>` per frame |
| `test perturb <ms>` | reshape the measured CSI for `<ms>` the way a body does: a fake crossing that tests detector, LED and alerts, not the radio |
| `test notify-fail on` / `off` | send notices to an unreachable address, to test the failure path |
| `test wifi-drop` | drop the router link; node-b rejoins on its next retry (30 s) |

Replay a raw recording through the detector on the PC (for tuning `gb_params_default()`; the nightly rig run saves 10 min recordings as `raw-<date>.csv` in its `hil-results` artifact):

```sh
build/host/gb_replay raw-2026-12-26.csv        # optional 2nd argument: another threshold
```

### Phone alerts

Wi-Fi and phone-alert settings stay out of git: copy `sdkconfig.defaults.local.example` to `sdkconfig.defaults.local`, fill in a 2.4 GHz network and a long random ntfy topic, delete `build/node-b/sdkconfig` so the new defaults apply, rebuild and flash node-b. Install the ntfy app and subscribe to the same topic. With no SSID or topic, node-b runs LED-only.

node-b joins the router and the beacon link follows the router's channel: node-a notices missing ACKs and searches channels 1-13 (`chan: <n>` in its log). A refused join is retried every 2 s, up to 5 times, on the last channel that worked (saved in flash), so a reset is back online in about 5 s. If the router goes away, node-b retries after 30 s, 60 s, 120 s, then every 5 min; the detector keeps its baseline while node-b scans for the router, and over any beacon gap shorter than 10 s.

| Notice | When |
|---|---|
| Sensor started | at boot, with the arming state |
| Doorway crossing | armed only, at most one per 30 s |
| Link lost / Link restored | node-a silent for 10 s; restored only follows a lost |
| Obstruction / Obstruction cleared | something in the doorway for 30 s, armed or not |
| Doorway changed | still obstructed after 5 min: node-b recalibrates and learns it as the empty doorway, armed or not |
| Armed / Disarmed | button, after the exit delay |

Press BOOT to arm: the LED blinks at 2 Hz for the 30 s exit delay, then blips every 2 s while armed. Press again to disarm. Arming survives a power cut. A press counts when the button is released.

Hold BOOT for 3 s to re-learn the empty doorway, for example after moving a board: the LED switches to the 1 Hz calibrating blink while you still hold it; step out of the doorway and it settles in about 10 s. Holding never changes the arming state and sends no notice.

### Tuning

Every detection setting lives in `gb_params_default()` (`components/gb_core/src/gb_params.c`); tune only there, re-run the host tests, rebuild. Capture a walk-through with `tools/capture.py`, look at it with `tools/plot.py`, or replay raw recordings through the detector with `gb_replay` and a different threshold.

## Install at home

At home the boards need no PC: node-a on any USB charger, node-b on another, and your 2.4 GHz Wi-Fi. The PC tools and the test rig are for development only.

1. Put your Wi-Fi and ntfy topic in `sdkconfig.defaults.local` (see Phone alerts). The deploy build keeps its own settings in `build/node-b-deploy/sdkconfig`: delete that file whenever you change `sdkconfig.defaults.local`, or the old values stay.
2. Erase each board once. A board that has been on the test rig keeps the rig's Wi-Fi, access-point pin and saved channel in flash, and those win over the build; erasing also clears the armed state.
   ```powershell
   powershell -File tools/idf.ps1 -Role node-b -Port COM5 erase-flash
   ```
3. Flash the deploy build, which leaves out the console test commands. Do this for both roles.
   ```powershell
   powershell -File tools/idf.ps1 -Role node-a -Deploy -Port COM5 flash
   powershell -File tools/idf.ps1 -Role node-b -Deploy -Port COM6 flash
   ```
4. Mount both boards firmly either side of the doorway, at about waist height, 0.8–2 m apart, so that cables cannot pull them. Moving a board later looks like someone standing in the doorway (see the Doorway changed notice).
5. Power both with the doorway empty for about 10 s. node-b learns the empty doorway, then sends "Sensor started".

Release builds (GitHub Releases, from a `v*` tag) are deploy builds of both roles, with no Wi-Fi settings: node-b runs LED-only until you build it yourself with `sdkconfig.defaults.local`.

### Flash a release

Unzip `ghost-beam-node-a.zip` and `ghost-beam-node-b.zip`, erase each board (step 2), then from inside each unzipped folder:

```sh
pip install esptool
python -m esptool --chip esp32 -p COM5 -b 460800 --before default_reset --after hard_reset write_flash "@flash_args"
```

## Results

From the test rig (boards about 30 cm / 1 ft apart on a desk in an office, nothing between them, Wi-Fi on), CI runs 51735005145, 51739290166 and 51764909922:

| Check | Result | Target |
|---|---|---|
| beacon link | 100 frames/s, 0 gaps, 0 queue drops | ≥ 95/s, < 1 % gaps |
| calibration after reset | 10.0 – 18.6 s | ≤ 120 s |
| fake crossing (`test perturb`) → `CROSSING` | 0.052 s, exactly one event | ≤ 0.3 s |
| idle score on real office CSI (32 s) | p99 0.85, max 1.07 | threshold 3.0 |
| 2 min idle | no events | none |
| link lost after node-a stops | 2.01 – 2.06 s | ≤ 2.1 s |
| exit delay | 29.8 s | 30 s |
| obstruction | 30.0 s, then cleared | 30 s |
| crossing → notice at ntfy (rig's own server) | 1.14 s | ≤ 5 s |
| Wi-Fi join after a reset | 4.6 s (worst of 3 resets) | ≤ 12 s |

Still to measure with a person in a real doorway:

| Check | Result | Target |
|---|---|---|
| real walk-throughs detected | pending | ≥ 19 / 20 |
| false crossings per idle hour | pending (nightly rig run) | ≤ 1 |
| crossing → phone, over the internet to ntfy.sh | pending | ≤ 5 s |

## Limitations and next steps

- No direction: it tells that someone crossed, not which way.
- One doorway per pair of boards; several doorways need several pairs.
- Tested only at about 30 cm on a desk, with a simulated body (`test perturb`); thresholds are not yet checked at a real doorway's 0.8–2 m or on real walk-throughs.
- A router channel change triggers a fresh calibration (about 10 s blind).
- If the Wi-Fi has several access points that cannot reach each other, notices only work from the one that reaches the ntfy server.

## Code rules

Function size follows the job the function does, as a guide:

| Function kind | Typical size |
|---|---|
| leaf / maths / predicate | 1-20 lines |
| core logic / transform | 20-50 lines; split when two phases appear or nesting passes 2-3 levels |
| orchestrator / state machine | a short list of calls; each case or stage kept small |
| init / dispatch | split per subsystem; long only as a data table, never as repeated code |

CI enforces hard limits with [lizard](https://github.com/terryyin/lizard) and fails the build on any breach:

| Check | Limit | Applies to |
|---|---|---|
| lines per function | 50 | C and Python |
| cyclomatic complexity | 10 | C and Python |
| parameters | 5 | C and Python |
| nesting depth | 3 | C (`main/`, `components/gb_core/`) |

A pure data table may go over the line limit with a `/* #lizard forgives */` comment and a reason next to it; nothing else may.

```sh
pip install lizard==1.26.2
lizard main components/gb_core -C 10 -L 50 -a 5 -End -T max_nesting_depth=3 -w
lizard tools hil tests/py -C 10 -L 50 -a 5 -w
```

## Host unit tests

```sh
git submodule update --init
cmake -S tests/host -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## Test rig (HIL)

A Raspberry Pi with both boards on its USB ports runs `hil/` after every push: GitHub builds the firmware, then the Pi flashes both boards and checks their serial output. node-b's Wi-Fi and ntfy settings come from the Pi (`/etc/ghost-beam-hil.env`), are written to node-b's NVS at flash time and masked in uploaded logs; notices go to the Pi's own ntfy server. The rig also pins node-b to the Pi's own access point (`HIL_WIFI_BSSID`), because the office network has the same name on access points that cannot reach each other. The Pi resets and controls the boards through the USB-serial lines, with no extra wiring.

| Pi USB port | Device name | Role |
|---|---|---|
| 1.4 | `/dev/gb-node-a` | node-a (beacon sender) |
| 1.5 | `/dev/gb-node-b` | node-b (CSI sensor) |

### Re-test the boards without rebuilding

GitHub → **Actions → hil → Run workflow**:

| Input | Meaning |
|---|---|
| branch | test the newest built firmware of this branch (test code from the same commit) |
| tests | only tests matching this pytest `-k` filter, e.g. `node_a`; empty = all |
| repeat | run 1–20 passes; the run page shows e.g. `7/10 passes` |
| flash | on: flash the boards first (pass 1 only); off: test what is already on them |
| marker | `not slow` (default, a few minutes) or `slow`: 1 h idle check and a 10 min raw CSI recording |

Every night at 02:00 IST, CI builds `dev` and runs the `slow` tests on the rig.

Or re-run only the `hil` job of an existing CI run. On the Pi by hand: `pytest hil/ --fw <folder with fw-node-a/ and fw-node-b/>`, or `--no-flash`.

Pull requests never run on the rig; only pushes to this repository and manual runs do.
