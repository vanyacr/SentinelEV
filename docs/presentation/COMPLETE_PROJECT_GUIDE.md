# SentinelEV from the beginning

Imagine a driver asking for 90 km/h while a vehicle ahead is slowing. How do you keep the request, recognise the danger, brake, explain the choice and later resume? SentinelEV solves this **in a teaching simulation** for the Wipro Automotive SmartEV Challenge. The computer plays both the physical world and the electric vehicle's electronic control unit (ECU). No physical car, laser, GPS receiver, CAN transceiver or certified safety function is involved.

## First five minutes

1. In Ubuntu at the project root run `bash run.sh`. Find request, target and actual speed at 20 seconds. The driver still wants 90, the controller commands zero and the car is still losing speed.
2. Run `bash dashboard.sh` and open the printed URL. Use Help, then Guide → M3. Compare those three numbers. Choose Systems to inspect what caused them.
3. Open Editor, choose Emergency braking, edit both distances to 20 m with closing speed 10 m/s and save. Predict the result, run and inspect tick 9. Exactly two seconds is outside the strict braking threshold.
4. Follow [each mission](MISSION_BY_MISSION_EXPLANATION.md), then trace [the code](SOURCE_CODE_WALKTHROUGH.md). Use [the team record](TEAM_CONTRIBUTIONS.md) to divide the demonstration.

## The assignment and design

The [brief](../../MASTER_CONTEXT.md) asks for seven missions worth 80 points, three bonuses worth 10, a report and a surprise round. The [contract](../../INTERFACE_CONTRACT.md) defines additional model assumptions. The original foundation wording in those files predates implementation. Use executable tests and source for current behaviour. The goal is repeatable evidence and explanations. A passing test does not predict a grade.

```text
CLI or browser inputs → validated CSV batches → forked sensor process
parent request → pipe → child → CAN records on response pipe
                              → local UDP messages
parent → validate → check age, heat and range → select response
       → update speed and charge → plan and move → logs and optional telemetry
browser ← local HTTP response ← completed drive
```

Each row below gives the meaning, design reason, implementation, example and a short viva answer. C files without a prefix live in src/.

### Computing and communication

| Idea and implementation | Everyday example | Evaluator question and answer |
|---|---|---|
| An ECU combines inputs and commands outputs. `drive.c` coordinates one `Vehicle` from `include/vehicle.h` so every task shares one current state. | A driver asks for speed but a hazard wins. | Is speed a sensor or output? Actual is the plant output. The next measured sample returns by pipe. |
| C11 gives explicit byte sizes and predictable memory layouts for local data. `Makefile` builds with GCC. Linux supplies POSIX processes, sockets, pipes and clocks. Bash launches the build. | Both ends agree how to read a two-byte number. | Why encode manually? Compiler padding and host byte order can differ. |
| A process has its own memory. `platform.c` forks after validation. The child produces inputs while only the parent writes vehicle state. | Two workers exchange written instructions. | Does a child assignment change the parent? No. Forked address spaces are separate. |
| IPC means inter-process communication. Two one-way pipes carry a six-byte request and eight-byte response header plus records. `ipc.c` retries interrupted and partial transfers under one deadline. | Order number and receipt must match. | Why close unused ends? A stray writer can prevent EOF. |
| CAN is a vehicle network. `can.c` models its messages with 12 bytes. ID occupies two bytes, then length, eight padded data slots and XOR. Big-endian puts the high byte first. | 40 km/h becomes 4000 hundredths, hex 0F A0. | Is this physical CAN? No. It is an educational wire format on pipes. |
| Cybersecurity filters unexpected data before handlers write. `platform_dispatch` checks ID, length, XOR, per-ID rate, then values including padding. | The sixth eligible speed frame is refused while a temperature reading can pass. | Does XOR authenticate? No. It detects some corruption. A checksum-valid invalid value still spends rate budget. |
| UDP sends independent datagrams. `v2v.c` uses real loopback sockets for vehicle-to-vehicle warnings. Exact BRAKE is five bytes. | A nearby car reports braking. | Is BRAKE plus newline accepted? No. Even a rejected datagram counts toward completion. |
| Cooperative scheduling runs callbacks in order. `scheduler.c` checks first tick and period. Decisions use simulation time. | Check heat each second and position every fifth second. | Why 71 ticks? Zero is the initial observation before 70 intervals. |
| `scenario.c` converts ordered CSV instructions to batches. Commands persist where appropriate. Speed, range and temperature refresh unless dropped. | Three missing speed updates test a disconnected sensor. | Does no obstacle mean stale? No. A fresh absence is valid information. |

### Motion, energy and safety

These calculations live in `control.c`. A flag records a condition. A state records the chosen action. Multiple flags can remain visible at once.

| Idea and implementation | Everyday example | Evaluator question and answer |
|---|---|---|
| `control_arbitrate` selects STOPPED, BRAKE, SLOW or CRUISE. Battery latch or stale input inhibits motion. Otherwise obstacle precedes a zero request, then V2V, low charge and ordinary demand. | An overheating battery overrides an obstacle and a radio warning. | Can a cap accelerate a low request? No, it limits the maximum target. |
| PID combines current error, accumulated error and its change. `pid_duty` also adds a target-based starting command. | A cyclist pushes harder uphill, then backs off as speed recovers. | Why freeze the integral at saturation? More accumulated error could prolong overshoot. |
| PWM means pulse-width modulation. The duty percentage models how much of each switching cycle is on. `control_step` converts duty to speed with inertia. | A command changes now, speed changes gradually. | Is PWM equal to speed? No. Units are percent and km/h. |
| SOC is battery charge remaining. Coulomb counting estimates charge from current times time. The model deducts 100 × 100 A × 10 s / (3600 × 50 Ah) ≈ 0.5556 points per powered interval with positive resulting speed. | A 21% start crosses below 20 after two powered intervals. | Why ten seconds? It accelerates consumption for the exercise. Vehicle dynamics still use one second. |
| Regenerative braking recovers modelled charge, 0.02 points per km/h lost under BRAKE. SOC stays in 0–100. | Losing 25 km/h recovers 0.5 points if there is room. | Does fault shutdown regenerate? No. |
| ADAS means driver assistance. `control_fusion` combines simulated laser range (LiDAR) and camera distance. Lower variance gives LiDAR four times the weight. | 18 and 19 m become (4 × 18 + 19) / 5 = 18.2 m. | Why combine? Each measurement has different assumed uncertainty. |
| TTC estimates time to collision under constant closing speed. Fresh present range divided by positive closing speed gives seconds. | 18.2 m / 10 m/s gives 1.82 s, so music is muted and braking wins. | What if the gap grows? TTC is unavailable. |
| `control_thermal` uses hysteresis, two switching thresholds that prevent rapid toggling. Coolant at least 90°C turns the fan on. At most 80°C turns it off. | At 85°C the previous fan state stays. | Is coolant the shutdown input? No. Battery above 60°C latches the fault. |
| A diagnostic trouble code (DTC) preserves the fault. On-board diagnostics (OBD) reads it. `control_obd` returns human-readable results. | P0A7E remains after cooling until a fresh safe clear request. | Is this a standard OBD wire protocol? No. It models queries and responses. |
| `control_watchdog` looks for invalid samples or age at least three ticks. It stops the vehicle until readings return. | Tick 9 is the last speed sample, so tick 12 is stale. | Can fresh data clear a battery latch automatically? No. The clear rule is independent. |

### Route and observation

| Idea and implementation | Everyday example | Evaluator question and answer |
|---|---|---|
| A* in `navigation.c` ranks cells by steps already taken plus Manhattan distance. Only four directions are legal. FIFO breaks ties. | A blocked road forces a new route from the current junction. | Why Manhattan? One move changes only one coordinate by one. Obstacles cannot reduce the lower bound. |
| `gps.c` and `gps.h` turn row and column into synthetic coordinates. Add 0.0005° per row to 12.9340 and per column to 77.5340. | (2,1) gives 12.9350, 77.5345. | Why repeat a GPS row? Time advanced while the vehicle held position. |
| `dashboard.c` prints scheduled observations. `events.c` records ordered changes. `run.sh` keeps plain logs separate from ANSI terminal controls. | Replay the fault after a demonstration. | Does the browser satisfy the text bonus? The terminal has its own tests. |
| `telemetry.c` serializes post-decision snapshots as JSON lines. `dashboard/server.c` runs the ECU privately and returns telemetry, events and stdout over HTTP. | Pause at the braking instant to answer a question. | Is pause controlling the ECU? No. The drive has finished. |
| `dashboard/index.html` structures the page, `style.css` styles it, `app.js` collects inputs, `recording.js` checks data and `views.js` draws gauges, maps and charts. | Select a marker to review the corresponding real sample. | Does JavaScript plan a route? No. It draws the exported path. |
| `tests/verify.sh` combines unit tests, process-level comparisons, sanitizers and Memcheck. `scenario_free` and `control_free_faults` release allocated memory. `platform_stop` closes resources and reaps the child. | Repeating a run should leave no open sensor pipes. | Why run both unit and integration tests? Correct modules can still disagree about timing or units. |

## Final results and limitations

The default run recorded 93.69 km/h peak, 43.86 mean, 55.76% final SOC, 26.1111 points used and 1.8698 recovered. It accepted 222 CAN records and rejected six. The 70 intervals comprise 46 CRUISE, five SLOW, ten BRAKE and ten STOPPED. See [verification notes](VERIFICATION.md) for evidence and future work. This model cannot certify real braking distances, physical battery performance or network security.
