# SentinelEV · Project study guide

Vaishnavi Mudhole and Vanya · Wipro Automotive SmartEV Challenge · The 70-Second Drive

Read chapters 1–3 to understand the system, 4–6 to practise a demonstration and 7–9 to discuss code and evidence. Use the [40-question practice set](VIVA_AND_SURPRISE_GUIDE.md) and [timed script](PRESENTATION_GUIDE.md) afterwards.

## Chapter 1 — Project introduction

Imagine a driver asking for 90 km/h while a vehicle ahead is slowing. How do you keep the request, recognise the danger, brake, explain the choice and later resume? SentinelEV solves this **in a teaching simulation** for the Wipro Automotive SmartEV Challenge. The computer plays both the physical world and the electric vehicle's electronic control unit (ECU). No physical car, laser, GPS receiver, CAN transceiver or certified safety function is involved.

An automotive ECU is a computer that reads inputs and decides what a vehicle subsystem should do. For example, it may decide whether to allow motor power or run a cooling fan. We built SentinelEV to practise those decisions without needing a vehicle. We want to show **what the driver asked for, what the controller allowed and what the vehicle actually did**.

Our objectives are to process sensor messages safely, regulate speed and charge, respond to hazards, adapt a route and leave reproducible evidence. The [assignment brief](MASTER_CONTEXT.md) defines seven missions and three bonuses. The [interface contract](INTERFACE_CONTRACT.md) records the timing, units, data layout and agreed simulation assumptions.

## Chapter 2 — Technologies used

| Technology | What it is and why we use it | Where to look |
|---|---|---|
| C11 and GCC | A compiled language and compiler. Fixed-width integers let us describe every message byte. | Makefile and src/ |
| Linux and POSIX | The operating system and programming interfaces for files, time, processes and networking. WSL runs Ubuntu on Windows. | src/platform.c and src/ipc.c |
| Processes and fork | Separate running programs with separate memory. The child supplies inputs and the parent controls the vehicle. | platform_start and sensor_loop |
| Pipes | Ordered byte streams between processes. One sends a request and one brings back a batch. | ipc_read and ipc_write |
| CAN-style messages | A vehicle message convention with an ID that identifies the contents. Our records travel by pipe. | src/can.c |
| UDP | A socket protocol that sends individual messages. We use the local computer's loopback address for vehicle warnings. | src/v2v.c |
| CSV | Plain text with comma-separated columns. It makes changing events and reviewing coordinates easy. | scenarios/, src/scenario.c and logs/gps.csv |
| Bash and Make | A shell and build tool that compile and start the correct executable. | run.sh and dashboard.sh |
| JSONL | One JSON data object on each line. Each line holds a completed observation, including nested sensor and route data. | src/telemetry.c |
| Local HTTP | Browser requests and responses to run a scenario privately and load the results. | dashboard/server.c |
| HTML and CSS | Page structure and styling for readable panels, keyboard focus and different screen widths. | dashboard/index.html and style.css |
| JavaScript, SVG and Canvas | Browser code, vector graphics and a drawing surface for playback controls, gauges, map and charts. | dashboard/app.js, recording.js and views.js |

## Chapter 3 — Complete architecture

```text
CLI or browser inputs → validated CSV batches → forked sensor process
parent request → pipe → child → CAN records on response pipe
                              → local UDP messages
parent → validate → check age, heat and range → select response
       → update speed and charge → plan and move → logs and optional telemetry
browser ← local HTTP response ← completed drive
```

1. Run `bash run.sh`. Bash builds the executable, preserves the previous output and captures plain stdout. `main` validates options. The defaults are 80% and scenarios/default.csv.
2. The parent creates one Vehicle with empty history and a dirty route. It validates the scenario before creating the child. A dirty route needs planning.
3. The child inherits the prepared batches. It cannot update the parent's vehicle by writing its own copy. Each side closes unused pipe ends.
4. Each tick the parent sends a six-byte request containing a four-byte tick and two-byte previous speed in hundredths. The child sends any radio packets first. The eight-byte response header contains the tick and two two-byte counts. CAN records follow on the pipe.
5. The parent checks the tick and consumes all announced items, including rejected ones. Partial pipe transfers keep the same two-second monotonic deadline. A missing item causes an error. Waiting an arbitrary time cannot prove completion.
6. The cooperative scheduler calls watchdog, thermal, fusion, arbitration and motion in order. A task runs when its first tick has arrived and the elapsed tick count is divisible by its period. Time zero accepts inputs but does not move the car or consume charge.
7. The drive updates navigation, runs diagnostics at 60, records decisions and optionally exports telemetry. Every fifth tick including zero produces a terminal observation and GPS row. At the end the parent closes files and descriptors, reaps the child and frees faults.

**What is predefined?** The road grid, initial charge, sensor events, driver requests, assignment thresholds and controller constants. The CSV provides a script of conditions.

**What is calculated?** Accepted inputs, warnings, PWM, actual speed, charge, braking, mute, fan, fault history, route and summary. The previous actual speed becomes the next measured speed after rounding. At tick 20 the driver still requests 90, the safety target is zero and actual speed is 68.49 km/h.

## Chapter 4 — Seven mandatory missions


Use `bash dashboard.sh`, open its URL and start with Default drive at 80%. Guide lists actual observations in the selected recording. Selecting an item seeks and pauses. If an event is absent, inspect the inputs first. The list is for navigation. Missions evaluates a narrower set of explicit observations. The full-process checks below are from `tests/integration.sh` via `bash tests/verify.sh`.

### Mission 1 · Startup and communication · 10 points

**Task.** Start a sensor process, accept `0,DRIVER,40 1` and show the drive every five seconds.

1. `src/platform.c` validates the scenario, creates IPC resources and forks in `platform_start`.
2. `platform_collect` requests tick zero. `src/can.c` dispatches 0x100. The two-byte speed divided by 100 gives 40 km/h. Music bit 1 requests playback.
3. `control_arbitrate` selects CRUISE. Tick zero is an observation so actual speed is zero. `dashboard_write` in `src/dashboard.c` prints at 0,5,…,70.

**Evidence.** Group 1 passed with 15 observations and plain logs. Guide → M1 shows the request. Inspect the music indicator.

**Evaluator questions**

1. Why two pipes? Each pipe has one direction. Requests and batches cannot be mistaken for each other.
2. Why do we check the tick in the response? A delayed or mismatched batch must never be applied to the wrong decision.

**Try** changing the command to `25 0`. Expect target 25 and music off.

### Mission 2 · Speed, duty and energy · 15 points

**Task.** Request 90 at tick 10, check saturation, warn above 80 and test a separate 21% start.

1. `src/control.c` computes error as target minus measured speed. Each positive driving tick proposes integral + error and uses error change (zero on first use).
2. `pid_duty` computes 100 × target / 120 + 1.2 × error + 0.10 × proposed integral + 0.05 × error change. Clamp to 0–100%. Freeze accumulated error if it would push farther into saturation.
3. `control_step` changes speed by (1.2 × duty − actual) / 4 bounded to −15…+12. A powered moving interval uses about 0.5556 SOC points. Crossing below 20 affects the next arbitration.

**Evidence.** Groups 2 and 9 passed. Peak 93.69 km/h and 18 overspeed ticks. Inspect Analytics → Speed and Motor duty. Run Low battery at 21%, then inspect the 30 km/h cap.

**Evaluator questions**

1. Why can actual exceed target? Feedback has memory and the plant has inertia.
2. What does PWM mean? Pulse-width modulation describes the fraction of a switching period that power is on. Here it is a simulated command.

**Try** starting at 20%. Exactly 20 does not trigger low charge. A lower request is never raised to 30.

### Mission 3 · Obstacle and braking · 15 points

**Task.** Present an obstacle at tick 20, then remove it at 30.

1. `0x120` supplies 18 m LiDAR, 19 m camera and 10 m/s closing.
2. `src/control.c:control_fusion` weights the distances 4:1, giving 18.2 m. Dividing by 10 gives 1.82 s.
3. Below two seconds, `control_arbitrate` selects BRAKE, target zero and mute. `control_step` removes up to 25 km/h per tick and adds 0.02 charge points per km/h lost. Absence releases the hazard.

**Evidence.** Group 3 passed. Guide → M3 → Emergency braking shows 68.5 km/h rounded, 18.20 m and 1.82 s. Compare tick 30. The run recovered 1.8698 points.

**Evaluator questions**

1. Why stay muted at zero? The reported obstacle still presents a hazard.
2. Why use 4:1 weights? The assumed variances are 0.04 and 0.16 square metres. Giving more weight to the more precise input produces the ratio.

**Try** setting both ranges to 20 m at 10 m/s. At exactly 2 s there is no emergency brake. Zero closing speed makes TTC unavailable.

### Mission 4 · Reroute and GPS · 10 points

**Task.** Plan from (0,0) to (7,7) and handle `25,CLOSE,4 7`.

1. `src/navigation.c:route_plan` minimises travelled steps plus absolute row and column differences. Equal scores follow insertion order with right, down, left, up expansion.
2. `src/can.c:closure` blocks the cell and marks the route dirty. `src/drive.c:navigation` replans before `route_step`. Movement requires a positive actual speed and a scheduled tick.
3. `src/gps.c:gps_write` records every five seconds. Latitude starts at 12.9340 and longitude at 77.5340. Add 0.0005 per row and column respectively.

**Evidence.** Groups 4 and 14 and the independent BFS comparison passed. Guide → M4 shows the change from (0,4). The first path needs 14 moves. The replacement needs 18 from that point. Eleven moves occurred overall. Final (2,1) gives 12.9350, 77.5345.

**Evaluator questions**

1. Why no arrival? The drive has at most 14 movement slots and includes stops and a detour.
2. Why replan from the current cell? Reusing the origin would give directions from a place the vehicle already left.

**Try** No path. Observe an empty route and a stationary map position even if the simulated motor is active.

### Mission 5 · Vehicle-to-vehicle warning · 5 points

**Task.** Accept an exact local BRAKE message at 35, restrict speed and expire it.

1. `src/v2v.c` sends UDP before the batch header. The parent can drain packets while waiting. It accounts for the announced count including invalid packets.
2. `platform_collect` records expiry at 35 + 5 = 40. `control_arbitrate` uses tick < expiry and min(request,20).
3. At 40 the warning expires unless renewed. Higher hazards can still win.

**Evidence.** Group 5 passed. Guide → M5 and Systems show the five capped observations and release.

**Evaluator questions**

1. Is this an emergency stop? It is a target limit.
2. Why use loopback? It exercises real UDP sockets on one machine without needing a second vehicle or internet.

**Try** a second BRAKE at 38. Expect expiry at 43. Lowercase brake does not activate it.

### Mission 6 · Thermal safety and diagnostics · 10 points

**Task.** Exercise cooling, shutdown, diagnostics, rejected clearance and recovery.

1. `src/control.c:control_thermal` turns the fan on at 95°C at 45 and off at 78°C at 50. Between 80 and 90 it holds state.
2. Battery 65°C at 55 exceeds 60. A P0A7E node is stored. Motion stops without regenerative credit.
3. At 60 the hot clear is denied. `src/drive.c:obd` calls `control_obd` for speed, coolant, charge and faults. Fresh battery 40°C plus a clear at 65 removes the code.

**Evidence.** Group 6 passed. Guide → M6 then Systems at 60 shows P0A7E. Compare 65 and the recovery.

**Evaluator questions**

1. Why retain a code after cooling? A latch requires an explicit safe clear.
2. What does OBD report? Speed, coolant, charge and stored faults, in that order. The simulation uses readable values.

**Try** removing the last CLEAR. Cooling alone cannot release the fault.

### Mission 7 · CAN filtering · 15 points

**Task.** Reject injected frames without letting them mutate sensor readings.

1. `src/scenario.c:attack` generates an unknown ID and wrong length at 15.
2. At 16 eight speed records replace the normal heartbeat. `src/can.c:can_begin_batch` resets counts. `platform_dispatch` checks ID, length, XOR, rate and values. Five pass and three exceed the per-ID limit.
3. At 17 a bad XOR is followed by a valid refresh. `src/events.c:record_frame` records rejections.

**Evidence.** Group 7 passed. Guide → M7 and Systems show one unknown, one length, three flood, one checksum, zero value rejections. The default run accepted 222.

**Evaluator questions**

1. Why check length first? An invalid length must never drive payload reads.
2. Does a bad checksum use a flood slot? No. Only checksum-valid records passing ID and length checks reach the rate counter.

**Try** an XOR attack on a new tick. Expect another checksum rejection and a valid speed refresh.


### Reading the safety panel

The controller keeps a set of warning bits so simultaneous hazards remain visible. A battery latch or stale required sensor forces STOPPED. Otherwise an obstacle hazard means BRAKE. A zero driver request stops. For positive requests the V2V cap of 20 takes priority over the low-charge cap of 30, then ordinary driver demand applies. SLOW describes a restricted target. A cap never raises a smaller request.

## Chapter 5 — Three official bonus features


### CSV replay · 4 points

`src/scenario.c:scenario_load` parses the entire ordered file before fork. The editor creates a private input. Group 8 confirmed deterministic replay. Group 15 rejected malformed input. Try the Malformed CSV preset and inspect the error. Why validate first? An invalid late row must not produce a partial drive.

### Live text display · 3 points

Use `bash run.sh --live` in an actual terminal. `src/dashboard.c:dashboard_write` supplies observations and `run.sh` separates live stderr from plain stdout. The terminal suite and pseudo-terminal comparison passed. Why does the browser say NOT VERIFIED? It only receives plain output. **The graphical dashboard is an additional presentation feature.**

### Freshness watchdog · 3 points

Run Sensor failure. `src/control.c:control_watchdog` detects the third missed speed refresh at tick 12, inhibits motion and releases when data returns at 13. Group 10 passed. Groups 11–13 covered combined hazards, priority and boundaries. Try only two missing refreshes. A previously valid sample of age two remains usable.

CSV makes surprise inputs reproducible. The live terminal makes changes visible while keeping output files clean. The watchdog prevents a quiet or disconnected sensor from being treated as indefinitely trustworthy. The live terminal paces the 15 scheduled screens about a second apart. Simulation time still advances in whole ticks.

## Chapter 6 — Graphical dashboard

We added an optional cockpit so an evaluator can pause at a decision and compare inputs with the result. It is separate from the three bonuses.

Run `bash dashboard.sh` and open http://127.0.0.1:8787/. The local C gateway serves fixed files and accepts a CSV plus initial charge. It launches the same executable with validated arguments inside a private directory. The parent exports one JSONL record after each tick when `SENTINELEV_TELEMETRY=1` is set. The response also includes the event log and plain terminal transcript. Missing or incomplete data causes an error.

The browser replays completed C telemetry. Seeking, slowing down or pausing cannot alter the ECU. **Run ECU** executes a new drive. **Play** moves through the current recording. **Guide** jumps to observed events. **Systems** shows faults, sensor ages and counters. **Analytics** supports hover, arrow keys and click-to-seek. **Missions** explains which observations were verified. Press P for presentation and F for fullscreen. Help contains the glossary.

**Prove it with a changed input.** Select Editor → Emergency braking. Set both distances to 20 m, leave closing speed at 10 m/s and save the row. Run ECU and seek to 9. TTC is 2 s and the obstacle alone does not trigger BRAKE. Change both to 19 m and repeat. TTC is now 1.9 s. The same C function produces a new response. Compare with the equivalent CSV through `SENTINELEV_TELEMETRY=1 bash run.sh --scenario FILE`. The readings are in logs/telemetry.jsonl. Unavailable readings appear as dashes.

## Chapter 7 — Individual contributions


This record distinguishes assignment responsibility from Git attribution. Compare [the brief](MASTER_CONTEXT.md), [integration notes](docs/contributions.md) and the commits below. The two students should each be able to explain a complete tick.


### Vaishnavi Mudhole · platform and security

`5178c1b`, authored by VaishnaviMudhole, contains platform and security work.

* `src/scenario.c` validates and replays events. `platform.c` and `ipc.c` manage the child, pipes, deadlines and cleanup. `scheduler.c` calls tasks at deterministic ticks.
* `can.c` encodes messages, checks incoming records and dispatches through function pointers. `v2v.c` handles loopback datagrams. These are the input side of missions 1, 5 and 7.
* `navigation.c` and `gps.c` implement mission 4. The platform branch also supplied terminal rendering, scenarios, tests and platform reports.

**Show it.** At tick 16 eight measured-speed records reach the parent. Explain why three fail. At 25 identify the closure, current cell and new route. At 35 distinguish the received warning from Vanya's target decision.

### Vanya · vehicle control and diagnostics

`54c5234`, authored by vanyacr, contains the controller and its unit tests. `0912edb` records the original shared foundation under the same account.

* `src/control.c` owns PID, duty and speed response, battery consumption, regenerative recovery and charge warnings for mission 2.
* Fusion, TTC, braking, mute and priority implement mission 3 and determine how the mission 5 cap interacts with other hazards.
* Fan hysteresis, fault storage, safe clearance and OBD implement mission 6. Sensor freshness implements the watchdog bonus. `tests/test_control.c` exercises these contracts.

**Show it.** At 20 explain why target is zero while actual speed is positive. At 60 explain why the stored code survives. At 65 show the two conditions for clearance.

### Shared integration and additional GUI

The assignment designates drive orchestration, logs, analytics, build and demonstration as shared responsibilities. Merge commits `06aa016` and `b2530a0` preserve both histories. Integration commit `6a8a6bc` on Vaishnavi's account connects the CLI, ordered callbacks, logging, diagnostics, GPS, test automation and reports. The earlier integration record acknowledges Codex assistance. Git authorship alone cannot establish how much discussion, testing or review each student performed.

The optional GUI commits on Vaishnavi's account are `5b085fe` (telemetry), `6f90b1f` (loopback service and cockpit) and `318862f` (browser checks and instructions). This final polish is Codex-assisted work on the separate local branch. It adds presentation tools, editor controls, verification and study material. It keeps the C algorithms and shared interfaces intact.

**Joint handoff.** Vaishnavi explains how a validated range reaches Vehicle. Vanya explains its impact on control. Both read the resulting log together and explain why the browser can pause without pausing the controller. Then swap roles for the watchdog example.


## Chapter 8 — Source code explanation

| File | Purpose and connection | Missions |
|---|---|---|
| include/vehicle.h | Defines Vehicle, samples, route, counters and fault nodes shared by the modules. | All |
| include/platform.h and include/control.h | Public function contracts let the scheduler call independently built modules. | All |
| src/main.c | main checks input options and calls drive_run or drive_live. | All |
| src/drive.c | run coordinates platform_collect, platform_schedule, navigation, observe, output and shutdown. | All |
| src/scenario.c | scenario_load creates per-tick inputs and attack records for sensor_loop. | 1, 7, CSV |
| src/platform.c and src/ipc.c | platform_start forks, platform_collect exchanges batches using exact transfers, platform_stop reaps. | 1, 5, 7 |
| src/can.c | can_encode, can_decode and platform_dispatch translate and validate records before handlers change inputs. | 1, 4, 6, 7 |
| src/v2v.c | v2v_pending and v2v_receive drain radio messages while preserving packet counts. | 5 |
| src/scheduler.c | platform_schedule runs ordered tasks when due, so navigation and motion share a clock. | All |
| src/control.c | The control functions described in chapter 4 read samples, set the state and update motion and charge. control_free_faults releases allocated codes. | 2, 3, 5, 6, watchdog |
| src/navigation.c and src/gps.c | route_plan builds the path, route_step moves when eligible and gps_write records the cell. | 4 |
| src/events.c and src/dashboard.c | record_frame and event_write preserve evidence. dashboard_write prints observations and decision_reason explains the winner. | All, text display |
| src/telemetry.c | telemetry_write reads the completed Vehicle and exports a snapshot. | Additional GUI |
| dashboard/server.c | execute starts the C program using separate arguments, waits for it and returns its results. | Additional GUI |
| dashboard/app.js, recording.js and views.js | start requests a recording, decode validates it and cockpit draws the selected observation. | Additional GUI |

### Three lines to explain at the keyboard

```c
else if (++p->seen[i] > 5)
```

In src/can.c the prefix increment counts the current eligible frame before testing the limit. Index i identifies the CAN rule. Another ID has its own count.

```c
v->fused_m = (4 * s->lidar_m.value + s->camera_m.value) / 5;
```

In src/control.c the sensor pointer provides the two readings. Four shares of LiDAR plus one of camera are divided by five. The result goes into the parent's vehicle.

```c
if (tick >= task->first && (tick - task->first) % task->period == 0) {
```

In src/scheduler.c the remainder operator checks whether a task is due. With first 5 and period 5 the movement task runs at 5 and 10, skipping zero. The table is checked for invalid periods first.

## Chapter 9 — Testing and results

Run `bash tests/verify.sh`. Unit tests check one subsystem at a time. Integration tests inspect actual executable output and compare independent runs. The integrated smoke check, 16 integration groups and six unit suites passed in ordinary and ASan/UBSan builds with leak detection. GCC produced no observed warnings under C11, Wall, Wextra and Wpedantic. All nine Valgrind checks passed. Instrumentation can find memory errors on exercised paths. It cannot prove every possible input safe.

Browser tests compared actual speed, SOC and grid position at every tick with C snapshots. They checked the editor, all eight examples, presentation mode and recorded event navigation. All 15 examples in the viva guide also ran through the terminal wrapper. Plain logs, GPS and events matched with telemetry enabled and disabled.

| Default drive measurement | Observed value |
|---|---|
| Speed, final / peak / interval mean | 72.00 / 93.69 / 43.86 km/h |
| Charge | 80.00% → 55.76%, 26.1111 points used and 1.8698 recovered |
| State durations | CRUISE 46 s, SLOW 5 s, BRAKE 10 s, STOPPED 10 s |
| CAN records | 222 accepted, 6 rejected (1 unknown, 1 length, 3 flood, 1 checksum) |
| Navigation | Two plans, 11 moves, 15 GPS samples, final (2,1), incomplete travel |

**Limits to disclose.** Very large UDP bursts can lose data. The separate stress run timed out at 4,096 and 65,507 bytes per packet. The ordinary five-byte burst succeeded. Several BRAKE messages in one tick may generate one expiry update. Zero SOC has no extra shutdown policy. GPS and physical motion are simulated. The browser cannot certify ANSI output, so demonstrate the original terminal separately. These results describe tested behaviour and carry no safety certification.
