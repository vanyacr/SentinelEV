# Shared interface contract

This is a design agreement for future implementation. Only the initialization macros, startup check and build scripts are operational. The exact C declarations in [vehicle.h](include/vehicle.h), [control.h](include/control.h) and [platform.h](include/platform.h) are authoritative. Changes require both owners to agree. Choices beyond the [assignment timeline](MASTER_CONTEXT.md) are project assumptions.

## State and ownership

One parent owns one Vehicle. Initialize fresh objects with VEHICLE_INITIALIZER and PLATFORM_INITIALIZER. The C aggregate defaults give zero speeds, duty, timers, flags, counters and PID history, STOPPED, null faults, invalid samples, music off, fan off, SOC 80%, origin and dirty route. Descriptors and child PID start at -1. Load the documented map before planning. Future CLI accepts finite SOC in [0,100] via `--soc VALUE` and a file via `--scenario PATH`. Reject invalid input before fork.

- Vehicle.tick and Sample.updated_tick are uint32_t simulation seconds. A valid sample at 0 is real. Never interpret an invalid zero as a reading. All physical values are double in the suffix units, temperatures in °C and percentages on a 0–100 scale.
- requested_kmh is persistent driver intent. target_kmh is the arbitration result. actual_kmh is the plant output and source of the next speed sample. A received speed updates sensors.speed_kmh only. music_requested remains set during mute.
- warnings is a uint32_t mask. Recompute all active conditions each tick even when overridden. Bits 0–5 are speed >80 (0x01), SOC <20 (0x02), obstacle hazard (0x04), active V2V (0x08), latched battery fault (0x10) and stale sensor (0x20). Keep CAN counters cumulative and separate.
- Vanya implements all control.h functions. Partner implements platform.h through gps_write including FrameRule callbacks and Task execution. Shared code owns drive_run, dashboard_write, event_write and main. Pointers are borrowed for the duration of calls. Only the parent allocates Dtc nodes, one per distinct NUL-terminated code. Unlink and free on authorized clear. control_free_faults releases all remaining nodes and resets the head.

## Wire agreement

Partner implements the following project-local IDs except the assigned 0x160. Use a 12-byte record, big-endian uint16 ID, uint8 length, eight data slots zero padded, then uint8 XOR of both ID bytes, length and exactly len payload bytes. Never transmit C struct padding. Multi-byte payloads are big-endian. Signed values use two's complement.

| ID | Length | Payload in order |
|---|---:|---|
| 0x100 | 3 | u16 requested speed in 0.01 km/h, u8 music 0/1 |
| 0x101 | 2 | u16 measured speed in 0.01 km/h |
| 0x120 | 7 | u8 present 0/1, u16 LiDAR cm, u16 camera cm, i16 closing cm/s |
| 0x130 | 4 | i16 coolant and i16 battery, each in 0.1°C |
| 0x131 | 1 | u8 clear request, must equal 1 |
| 0x160 | 2 | u8 row, u8 column, each 0–7 |

Reset seen before every batch. Look up FrameRule in table order above. Reject unknown IDs, then mismatched or >8 lengths before reading data, then bad XOR. Increment that ID's seen counter for checksum-valid records and reject counts >5. Validate values before any mutation. Count one outcome per record in CanStats. Only valid records reach handlers. Last valid sample wins and gets the current tick. A closure sets blocked and dirty. Clear requests last one tick. At 16 replace the normal speed sample with eight identical copies. At 17 include a valid refresh alongside the corrupt test frame.

## Synchronization and scenario assumptions

platform_start validates CSV, binds a UDP socket on 127.0.0.1 with an ephemeral port, creates request and response pipes and forks. Child closes the inherited receiver and sends from a separate loopback socket to the known port. Close unused pipe ends. Parent and child use exact reads/writes with EINTR retry and big-endian integers.

1. Parent platform_collect sends one request (u32 tick, u16 previous actual speed rounded to hundredths). Only one request may be outstanding.
2. Child applies events for this tick in file order, emits UDP first, then writes a batch header (u32 tick, u16 frame count, u16 sent datagram count) and exactly that many CAN records. Limit each count to 256. Zero counts are legal.
3. Parent validates the matching tick and counts, consumes the entire frame batch and accounts for all scheduled datagrams before returning. The final counted item completes the tick, including a rejected item. An empty batch completes at the header. Use a dedicated local test socket with no competing senders. Reject unexpected sources and truncated or extra packets. Bound waits by a 2 s monotonic I/O deadline. Timeout, wrong tick, unexpected EOF or count mismatch aborts the drive. Never advance on a sleep or an empty nonblocking read.
4. The next request acknowledges completion of all parent tasks. After tick 70 close the request pipe, close sockets and reap the child with waitpid. On failure stop output, close descriptors and terminate/reap a remaining child. Handle broken pipes as errors.

Proposed CSV is ASCII `tick,event,args` with decimal tick 0–70, nondecreasing, one event per line, no quoting. args is space-separated. DRIVER takes km/h and music bit, RANGE takes present, LiDAR m, camera m and closing m/s, TEMP takes both °C values, CLOSE takes row and column, CLEAR takes 1, UDP takes literal text, ATTACK takes UNKNOWN, LENGTH, FLOOD or XOR, DROP takes SPEED, RANGE or TEMP for one tick. Reject unknown events, malformed or unrepresentable values. Hold sensor values and refresh all three sample groups every tick unless dropped. Initial range is absent with zeros, coolant and battery start at 25°C. Send driver and other discrete commands only on event ticks.

## Deterministic order

Ticks 0 through 70 inclusive give 71 observations and 70 one-second intervals. Tick 0 processes inputs and decisions without integrating or moving. For t > 0 integrate once using that tick's decision. Wall time never sets vehicle time. platform_schedule walks tasks in array order when t >= first and (t - first) modulo period is zero. Zero period is invalid. Shared code calls the following phases in order, using the table for periodic Vehicle callbacks and explicit calls for I/O.

1. Clear one-shot requests, collect and validate inputs. Exact five bytes BRAKE from loopback set v2v_until = tick + 5. Active iff tick < v2v_until. A repeat renews it. Drop all other messages including trailing NUL or newline.
2. Run control_watchdog, control_thermal, control_fusion, control_arbitrate and control_step every tick. Refresh speed and charge flags after integration. Threshold crossings from integration affect the next arbitration.
3. Run route_plan if dirty, then route_step at 5,10,…,70 only if actual speed >0. Path includes start and goal, count is its length, next begins at 1. Use A* with right, down, left, up expansion, FIFO ties on equal f. Hold position at goal or on no path, log no path and retry on map change.
4. At 60 call control_obd for speed 0x0D, coolant 0x05, charge 0x5B and faults in order. Return human-readable values in simulation units, then stored codes. OBD_FAULTS is an internal selector. No standardized wire encoding is implied.
5. Record events and analytics each tick. Every multiple of five including 0 and 70 write dashboard and logs/gps.csv with header `time,row,column,latitude,longitude`, four decimal coordinates and stationary repeats. Live display may refresh every tick on a terminal. Keep escape codes out of files. Summarize outcomes only after completion.

## Control assumptions for tuning and tests

- Invalid speed, temperature or range group, or age >=3 ticks, forces STOPPED with zero PWM until all are fresh. An explicit absence is fresh. Never clear on stale temperature. Treat watchdog failure as an inhibit. Within normal arbitration use battery fault STOPPED > obstacle BRAKE > V2V SLOW (cap 20) > low SOC SLOW (cap 30) > driver CRUISE. Caps never raise the request. A zero request stops. STOPPED and BRAKE command zero target.
- Fan switches on at coolant >=90 and off at <=80, holding in between. Battery >60 latches P0A7E and immediately zeros speed. Require a clear request and fresh battery <=60 to resume. Schedule clear attempts at 60 and 65. Denial is a logged event.
- Use normalized inverse variances 0.04 and 0.16 m² (weights 0.8 and 0.2). For present and positive closing speed, TTC = fused distance / closing speed. Otherwise invalidate TTC. Brake strictly below 2 s. Keep BRAKE and mute while hazardous even after reaching zero. Restore requested music when braking ends.
- Initial model for testing, untuned. At dt=1 s use error = target minus measured km/h. PWM percent = clamp(100 × target / 120 + 1.2 × error + 0.10 × integral + 0.05 × derivative, 0, 100). Integral accumulates error × dt, freeze when pushing further into saturation. Derivative is error change / dt, zero on first step. Reset PID history on BRAKE or STOPPED. Normal speed change is (1.2 × PWM − actual) / 4 per second, bounded to [-15,+12] km/h per tick. BRAKE loses up to 25 km/h per tick. Floor speed at zero. Speed caps constrain targets, so actual speed can lag.
- For each powered interval with positive resulting speed and PWM, subtract 100 × 100 A × 10 s / (3600 × 50 Ah) percentage points. The ten-second factor applies only here. During BRAKE add 0.02 points per km/h lost. No regeneration on fault stops. Clamp SOC to [0,100].

## Errors and evidence

Integer functions return 0 on completion and -1 on fatal failure with errno. platform_dispatch returns 1 for a counted rejection and route_plan returns 1 for no path (empty path, dirty cleared). These are handled events. Abort on failed allocation, required logging or transport errors. Report tick and component to stderr, ensure safe zero output and return nonzero. Shared event_write appends ordered tick, kind and detail records to logs/events.log for the current drive. Log state changes, decisions, rejections and fault transitions. Never use wall timestamps in replay comparisons.

Each owner tests their rows in MASTER_CONTEXT.md plus boundary values, invalid inputs and cleanup. Joint tests cover simultaneous hazards, exact tick counts, repeated-run equality, 15 GPS samples, child failure, missing samples and the 21% run. Add AddressSanitizer and UndefinedBehaviorSanitizer builds with leak detection and a separate Valgrind run when modules exist. Record actual commands, expected and observed results and responsible functions in docs. Foundation smoke results prove startup only.
