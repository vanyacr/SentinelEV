# SentinelEV | Integrated technical report

## Drive results

PES University  /  SmartEV Challenge  /  Linux and C11

Vaishnavi Mudhole and Vanya

SentinelEV models the decisions an electric vehicle controller makes when driver requests, road conditions, battery limits and sensor failures compete. The experiment asks whether a parent process can make repeatable decisions from asynchronous inputs and explain each decision afterward.

### Baseline evidence

The default drive ran from tick 0 through 70 with an initial charge of 80%. It produced 71 decisions, 15 dashboard observations and 15 GPS records. The second run reproduced all three output streams byte for byte.

- Speed peaked at 93.69 km/h. The mean of the 70 end-of-interval speeds was 43.86 km/h. Actual speed exceeded 80 km/h on 18 ticks.
- The four states accounted for 46 CRUISE, 5 SLOW, 10 BRAKE and 10 STOPPED observations.
- Charge fell to 55.76%. The model consumed 26.1111 percentage points and recovered 1.8698 through braking.
- Exactly 222 CAN records passed validation. Six were rejected.
- The vehicle moved 11 cells and ended at (2,1). The closure and stationary intervals left it 11 moves short of the goal.

### How to read the results

Requested speed represents persistent driver intent. Target speed is the result of arbitration. Actual speed follows the simulated plant. At tick 35 the target fell to 20 km/h while actual speed was still 45 km/h. Treating the target as a measured speed would conceal that lag.

This is an educational simulation. The experiment establishes behavior under the supplied model and tests. It does not establish road safety, certification or a grade.

## Process architecture

### Ownership and synchronization

The parent owns one Vehicle and all fault nodes. Before fork, platform_start validates the complete ASCII scenario and creates two connected IPv4 loopback sockets and two pipes. Each process closes unused ends. The child reads the prepared batches and emits measurements. Only the parent updates Vehicle.

The parent sends a six-byte request. It contains a four-byte simulation tick and two bytes of previous actual speed rounded to hundredths of a km/h. The child sends UDP first. The response pipe carries the tick, a two-byte CAN count and a two-byte datagram count followed by fixed-size records. Each count is bounded at 256.

### One observation

- Clear the previous one-shot request. Collect all announced inputs, including rejected items, under one monotonic two-second deadline.
- Run watchdog, thermal control, fusion, arbitration and plant update in table order. Tick zero selects a state without integrating time.
- Replan on a dirty map and consider a move every fifth tick after zero. At 60, issue four diagnostic queries.
- Append decisions and events. Publish dashboard and GPS observations every five ticks. Only then issue the next request.

Scheduling uses tick >= first and (tick - first) modulo period equal to zero. A zero period is rejected before any callback runs. The live display pauses between screens outside the transport transaction. It never changes simulated time.

### Failure handling

Exact transfers retry interruptions and account for partial progress. A wrong tick, unexpected EOF, invalid count, timeout or failed required output aborts the drive. Cleanup closes endpoints, reaps the child with waitpid and frees fault nodes. The error path reports the component and tick on stderr. Summary output follows successful teardown only.

## Control and energy

### Decisions and state transitions

Freshness is a separate motion inhibit. Missing inputs, future timestamps, nonfinite values or age of at least three ticks force STOPPED. For fresh inputs, the priority is battery fault, obstacle, V2V, low charge, then driver request. The warning mask retains simultaneous conditions.

A battery fault commands immediate zero speed and PWM. An obstacle selects BRAKE and mutes requested music. A zero driver request stops. With positive demand, V2V selects SLOW capped at 20 km/h, otherwise SOC below 20% selects SLOW capped at 30. Caps never increase a request. Unrestricted demand selects CRUISE.

### PID and speed response

At one-second intervals, e is target minus measured speed. The candidate integral is I + e. The derivative is e minus the previous error, initially zero. The provisional duty uses feed-forward plus three feedback terms.

- PWM = clamp(100 x target / 120 + 1.2e + 0.10(I + e) + 0.05D, 0, 100).
- Speed change = clamp((1.2 x PWM - actual) / 4, -15, +12) km/h.

The stored integral freezes when the error drives saturation farther. BRAKE and STOPPED reset PID history. At tick 10 the 90 km/h request saturated PWM at 100%. Actual speed first triggered the warning at tick 13, reaching 88.29 km/h.

### Charge accounting

For a powered interval with positive speed and duty, the charge drop is 100 x 100 A x 10 s / (3600 x 50 Ah), or 0.5556 percentage points. Only this calculation uses ten equivalent seconds. A 21% start reached 19.8889% at tick 2. The next arbitration capped the target at 30. Integration updates the warning immediately, while a new target takes effect next tick.

## Hazards and diagnostics

### Sensor fusion and regenerative braking

LiDAR and camera variances of 0.04 and 0.16 square metres give inverse-variance weights of 0.8 and 0.2. For a present obstacle with positive closing speed, TTC is fused distance divided by closing speed. Zero or negative closing speed makes TTC unavailable.

At tick 20, 0.8 x 18 + 0.2 x 19 = 18.2 m. At 10 m/s this gives 1.82 s, below the strict 2 s threshold. Braking removed 25 km/h from 93.49 km/h and restored 0.50 percentage points. Each braking interval loses at most 25 km/h and restores 0.02 points per km/h lost. The state and mute persisted at zero speed until tick 30.

The thresholds fixture distinguished 2.0000 s from 1.9990 s. Only the latter triggered braking. The display uses four decimal places to make this boundary visible.

### Cooling and stored faults

The fan turns on at 90 C or above, turns off at 80 C or below and retains its state in between. The default inputs 95 C and 78 C changed it at ticks 45 and 50. A battery measurement above 60 C latches one P0A7E node. Repeated hot readings do not duplicate it.

At 55 the battery reached 65 C. At 60 a clear was denied. OBD returned speed 0.00 km/h, coolant 78.0 C, charge 59.09% and P0A7E. At 65 the battery was 40 C and the explicit clear freed the node. The vehicle resumed at 12 km/h.

### Concurrent hazards

With 19% initial charge, priority.csv activated battery, obstacle, V2V and low-charge bits together. The first decision was STOPPED. Clearing the cooled fault exposed BRAKE, removing the obstacle exposed the 20 cap, and V2V expiry exposed the 30 cap. A stale temperature group cannot authorize a clear.

## Communication and validation

### CAN-style transport

Each 12-byte record contains a big-endian two-byte ID, length, eight zero-padded slots and XOR over both ID bytes, length and declared data. Signed fields use two's complement. Dispatch checks the ID before reading a payload, then length, checksum, quota and value constraints.

The six entries cover driver 0x100, speed 0x101, obstacle 0x120, temperatures 0x130, clear 0x131 and closure 0x160. A valid record invokes its function pointer. A rejected record changes only accounting. Quotas reset per ID per tick. A checksum-valid invalid value still consumes quota.

- Tick 15 rejected 0x666 and a short speed record.
- Tick 16 replaced the normal speed heartbeat with eight copies. Five passed and three exceeded quota.
- Tick 17 rejected a corrupted checksum and retained a separate valid speed refresh.

### UDP and V2V

The loopback receiver accepts only its connected sender. The parent checks truncation and exact payload length. A five-byte BRAKE at 35 set exclusive expiry to 40. The target stayed capped through 39 and returned to 90 at 40. An additional valid packet renews expiry. A trailing NUL or newline invalidates the command.

Early draining reduces queue pressure. The parent verifies the eventual count before applying the command. At a measured receive buffer of 425,984 bytes, 255 messages of 4,096 bytes plus BRAKE succeeded. With 65,507-byte messages the same test timed out. The receiver did not silently advance.

XOR detects some corruption but cannot authenticate a sender. The local protocol models CAN-style validation and loopback traffic. It does not model physical CAN arbitration, bus timing or an authenticated vehicle network.

## Navigation and observability

### Shortest path

The map is an eight-by-eight grid. A* chooses the lowest g + h. The cost g counts moves already taken and h is Manhattan distance to (7,7). Every legal move costs one and reduces this distance by at most one, so the estimate cannot overstate the shortest remaining path. Ties use insertion order with right, down, left and up expansion.

Parent pointers reconstruct a path including both endpoints. The initial solution took seven moves right and seven down. The independent BFS test agreed with A* for 4,160 start and closure combinations. A blocked goal yields an empty route and a logged no-path condition.

### What actually happened

The vehicle reached (0,4) at tick 20. At 25 the closure blocked (4,7). A new search from (0,4) found an 18-move path back through the left side. At this observation the car was stationary. Holds at 25, 55 and 60 left only 11 actual moves during the entire run.

The final point was (2,1), latitude 12.9350 and longitude 77.5345. Latitude is 12.9340 + 0.0005 x row and longitude is 77.5340 + 0.0005 x column. Integer ten-thousandths keep the CSV decimal separator stable. The grid is an abstract progress model independent of physical distance travelled.

### Three bonuses

CSV supports eight event kinds and validates fixed-point inputs before fork. DROP suppresses a single heartbeat while preserving held values. The dashboard shows 15 observations with ANSI rendering on a terminal and plain-text logging. The watchdog stopped motion on the third missing speed refresh at 12 and recovered at 13. The event stream records every tick, including transitions hidden between display frames.

## Traceability and evaluation

The brief assigns 80 points to seven missions, 10 to bonuses, 5 to the report and 15 to the surprise round and viva. These are assessment weights. Only the assessors can award marks.

### Executable evidence

- M1 / 10. platform_start, platform_collect and dashboard_write. Integration group 1 verifies startup, 40 km/h demand, music and observation counts.
- M2 / 15. control_arbitrate and control_step. Groups 2 and 9 verify saturation, warning, charge accounting and the 21% run.
- M3 / 15. control_fusion and control_step. Groups 3 and 13 verify 1.82 s, the strict boundary, mute, release and regeneration.
- M4 / 10. route_plan, route_step and gps_write. Groups 4 and 14 verify rerouting, stationary positions and an unreachable goal.
- M5 / 5. v2v_receive and control_arbitrate. Group 5 and replay tests verify delivery, rejection and expiry.
- M6 / 10. control_thermal and control_obd. Groups 6, 11 and 13 cover hysteresis, denial, recovery and four OBD responses.
- M7 / 15. platform_dispatch and record_frame. Group 7 compares all six rejection records in order.

### Verification scope

Smoke, six regular C suites and 16 integrated groups passed normally and under ASan, UBSan and leak detection. Nine Valgrind runs reported zero errors. A live terminal run reproduced all three plain outputs. The optional maximum-size stress failure is documented separately in the test report.

Bonus evidence covers scenario replay (4), terminal rendering (3) and watchdog recovery (3). The written report (5) and the rehearsal material for the viva (15) accompany the submission. A live assessment remains pending.

## Contributions and limits

### Individual responsibilities

Vaishnavi Mudhole implemented the process, communication, security, scheduling, replay, navigation, GPS and dashboard modules with tests. Vanya implemented freshness, thermal control, diagnostics, sensor fusion, arbitration, PID, plant dynamics, energy accounting and the control suite.

The integration branch retains both histories. Shared integration connects the CLI, scheduled control pipeline, per-record event recorder, dashboard, GPS lifetime, analytics and QA. The integration and supporting materials were prepared with Codex assistance for review by both students.

### Limits that matter

- Time advances in integer observations. The plant and charge scaling are simplified. No physical actuator or calibrated pack is present.
- The inherited low-charge rule caps speed even when SOC clamps to zero. In the 21% default run this first occurred at tick 49. The model can subsequently command motion with zero indicated charge. A depleted-pack shutdown requires a separate agreed rule.
- The grid cannot guarantee arrival during the 70 intervals. The baseline ends at (2,1). An isolated no-closure test reaches the goal.
- UDP remains best effort. Loss in an extreme burst aborts the transaction. Local sender filtering and XOR do not establish trust.
- Output paths are shared within a working directory. Start independent runs in separate directories to avoid overwriting evidence.

### Next experiments

Calibrate the plant against recorded traces and specify a zero-energy state. Compare normalized energy estimates with measured current. Test bounded network queues and loss recovery under repeatable load. Extend the grid horizon independently from the assessed timeline and introduce route-distance units before comparing GPS with speed.

Reproduction starts with make -B test, bash tests/verify.sh and ./run.sh. See README.md, docs/test-results.md and docs/demo.md for the exact procedures.
