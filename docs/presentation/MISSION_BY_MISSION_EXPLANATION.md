# Mission demonstration and viva

Use `bash dashboard.sh`, open its URL and start with Default drive at 80%. Guide lists actual observations in the selected recording. Selecting an item seeks and pauses. If an event is absent, inspect the inputs first. The list is for navigation. Missions evaluates a narrower set of explicit observations. The full-process checks below are from `tests/integration.sh` via `bash tests/verify.sh`.

## 1 · Startup and communication · 10 points

**Task.** Start a sensor process, accept `0,DRIVER,40 1` and show the drive every five seconds.

1. `src/platform.c` validates the scenario, creates IPC resources and forks in `platform_start`.
2. `platform_collect` requests tick zero. `src/can.c` dispatches 0x100. The two-byte speed divided by 100 gives 40 km/h. Music bit 1 requests playback.
3. `control_arbitrate` selects CRUISE. Tick zero is an observation so actual speed is zero. `dashboard_write` in `src/dashboard.c` prints at 0,5,…,70.

**Evidence.** Group 1 passed with 15 observations and plain logs. Guide → M1 shows the request. Inspect the music indicator.

**Question.** Why two pipes? Each pipe has one direction. Requests and batches cannot be mistaken for each other. **Try** changing the command to `25 0`. Expect target 25 and music off.

## 2 · Speed, duty and energy · 15 points

**Task.** Request 90 at tick 10, check saturation, warn above 80 and test a separate 21% start.

1. `src/control.c` computes error as target minus measured speed. Each positive driving tick proposes integral + error and uses error change (zero on first use).
2. `pid_duty` computes 100 × target / 120 + 1.2 × error + 0.10 × proposed integral + 0.05 × error change. Clamp to 0–100%. Freeze accumulated error if it would push farther into saturation.
3. `control_step` changes speed by (1.2 × duty − actual) / 4 bounded to −15…+12. A powered moving interval uses about 0.5556 SOC points. Crossing below 20 affects the next arbitration.

**Evidence.** Groups 2 and 9 passed. Peak 93.69 km/h and 18 overspeed ticks. Inspect Analytics → Speed and Motor duty. Run Low battery at 21%, then inspect the 30 km/h cap.

**Question.** Why can actual exceed target? Feedback has memory and the plant has inertia. **Try** starting at 20%. Exactly 20 does not trigger low charge. A lower request is never raised to 30.

## 3 · Obstacle and braking · 15 points

**Task.** Present an obstacle at tick 20, then remove it at 30.

1. `0x120` supplies 18 m LiDAR, 19 m camera and 10 m/s closing.
2. `src/control.c:control_fusion` weights the distances 4:1, giving 18.2 m. Dividing by 10 gives 1.82 s.
3. Below two seconds, `control_arbitrate` selects BRAKE, target zero and mute. `control_step` removes up to 25 km/h per tick and adds 0.02 charge points per km/h lost. Absence releases the hazard.

**Evidence.** Group 3 passed. Guide → M3 → Emergency braking shows 68.5 km/h rounded, 18.20 m and 1.82 s. Compare tick 30. The run recovered 1.8698 points.

**Question.** Why stay muted at zero? The reported obstacle still presents a hazard. **Try** setting both ranges to 20 m at 10 m/s. At exactly 2 s there is no emergency brake. Zero closing speed makes TTC unavailable.

## 4 · Reroute and GPS · 10 points

**Task.** Plan from (0,0) to (7,7) and handle `25,CLOSE,4 7`.

1. `src/navigation.c:route_plan` minimises travelled steps plus absolute row and column differences. Equal scores follow insertion order with right, down, left, up expansion.
2. `src/can.c:closure` blocks the cell and marks the route dirty. `src/drive.c:navigation` replans before `route_step`. Movement requires a positive actual speed and a scheduled tick.
3. `src/gps.c:gps_write` records every five seconds. Latitude starts at 12.9340 and longitude at 77.5340. Add 0.0005 per row and column respectively.

**Evidence.** Groups 4 and 14 and the independent BFS comparison passed. Guide → M4 shows the change from (0,4). The first path needs 14 moves. The replacement needs 18 from that point. Eleven moves occurred overall. Final (2,1) gives 12.9350, 77.5345.

**Question.** Why no arrival? The drive has at most 14 movement slots and includes stops and a detour. **Try** No path. Observe an empty route and a stationary map position even if the simulated motor is active.

## 5 · Vehicle-to-vehicle warning · 5 points

**Task.** Accept an exact local BRAKE message at 35, restrict speed and expire it.

1. `src/v2v.c` sends UDP before the batch header. The parent can drain packets while waiting. It accounts for the announced count including invalid packets.
2. `platform_collect` records expiry at 35 + 5 = 40. `control_arbitrate` uses tick < expiry and min(request,20).
3. At 40 the warning expires unless renewed. Higher hazards can still win.

**Evidence.** Group 5 passed. Guide → M5 and Systems show the five capped observations and release.

**Question.** Is this an emergency stop? It is a target limit. **Try** a second BRAKE at 38. Expect expiry at 43. Lowercase brake does not activate it.

## 6 · Thermal safety and diagnostics · 10 points

**Task.** Exercise cooling, shutdown, diagnostics, rejected clearance and recovery.

1. `src/control.c:control_thermal` turns the fan on at 95°C at 45 and off at 78°C at 50. Between 80 and 90 it holds state.
2. Battery 65°C at 55 exceeds 60. A P0A7E node is stored. Motion stops without regenerative credit.
3. At 60 the hot clear is denied. `src/drive.c:obd` calls `control_obd` for speed, coolant, charge and faults. Fresh battery 40°C plus a clear at 65 removes the code.

**Evidence.** Group 6 passed. Guide → M6 then Systems at 60 shows P0A7E. Compare 65 and the recovery.

**Question.** Why retain a code after cooling? A latch requires an explicit safe clear. **Try** removing the last CLEAR. Cooling alone cannot release the fault.

## 7 · CAN filtering · 15 points

**Task.** Reject injected frames without letting them mutate sensor readings.

1. `src/scenario.c:attack` generates an unknown ID and wrong length at 15.
2. At 16 eight speed records replace the normal heartbeat. `src/can.c:can_begin_batch` resets counts. `platform_dispatch` checks ID, length, XOR, rate and values. Five pass and three exceed the per-ID limit.
3. At 17 a bad XOR is followed by a valid refresh. `src/events.c:record_frame` records rejections.

**Evidence.** Group 7 passed. Guide → M7 and Systems show one unknown, one length, three flood, one checksum, zero value rejections. The default run accepted 222.

**Question.** Why check length first? An invalid length must never drive payload reads. **Try** an XOR attack on a new tick. Expect another checksum rejection and a valid speed refresh.

## Official bonuses

### CSV replay · 4 points

`src/scenario.c:scenario_load` parses the entire ordered file before fork. The editor creates a private input. Group 8 confirmed deterministic replay. Group 15 rejected malformed input. Try the Malformed CSV preset and inspect the error. Why validate first? An invalid late row must not produce a partial drive.

### Live text display · 3 points

Use `bash run.sh --live` in an actual terminal. `src/dashboard.c:dashboard_write` supplies observations and `run.sh` separates live stderr from plain stdout. The terminal suite and pseudo-terminal comparison passed. Why does the browser say NOT VERIFIED? It only receives plain output. **The graphical dashboard is an additional presentation feature.**

### Freshness watchdog · 3 points

Run Sensor failure. `src/control.c:control_watchdog` detects the third missed speed refresh at tick 12, inhibits motion and releases when data returns at 13. Group 10 passed. Groups 11–13 covered combined hazards, priority and boundaries. Try only two missing refreshes. A previously valid sample of age two remains usable.
