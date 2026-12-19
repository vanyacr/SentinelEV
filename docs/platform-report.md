# SentinelEV platform implementation and handoff

**Branch** `feature/platform-security` · **Foundation base** `0912edb`

The platform can replay 71 observations, validate CAN records, receive loopback
V2V messages, plan a route and render a supplied Vehicle. The shared executable
still runs the foundation startup check. No control model, integrated trip,
safety certification or grading outcome is claimed.

See the [30-minute walkthrough, demo and 30 viva answers](platform-walkthrough.md).
The [brief](../MASTER_CONTEXT.md), [contract](../INTERFACE_CONTRACT.md) and
[public platform declarations](../include/platform.h) remain authoritative.

## Individual contribution

My work on this branch covers Linux process and pipe handling, the CAN codec
and rejection rules, the deterministic scheduler, scenario replay and injected
test frames, loopback UDP, A* routing, GPS, platform tests and build targets.
For the shared display I implemented the read-only dashboard renderer and
its tests. Vanya owns the control pipeline and fault handling. We still need
to integrate the drive, event log, analytics, output lifecycle and final demo.

## File inventory for batches 1–5

All paths below are additions relative to the foundation except Makefile.

| Area | Files | Purpose |
|---|---|---|
| Build | `Makefile` (modified) | Explicit production sources, focused targets, aggregate tests and optional burst probe |
| CAN | `src/can.c`, `src/can.h` | Serialization, decoding, rule table, validation and six callbacks |
| Processes | `src/platform.c`, `src/ipc.c`, `src/ipc.h` | Fork, pipe protocol, monotonic deadlines, signal handling and cleanup |
| Scheduling | `src/scheduler.c` | Ordered periodic task execution |
| Replay | `src/scenario.c`, `src/scenario.h` | Checked fixed-point parsing and per-tick batches |
| V2V | `src/v2v.c`, `src/v2v.h` | Connected loopback sockets, early receive, count and payload checks |
| Route and position | `src/navigation.c`, `src/gps.c`, `src/gps.h` | Map, A*, movement and shared coordinate conversion |
| Display | `src/dashboard.c` | Plain or ANSI display of parent-owned data |
| Scenarios | `scenarios/default.csv`, `low-battery.csv`, `sensor-failure.csv`, `combined-faults.csv`, `malformed.csv` in the same directory | Mission inputs, sustained demand, missing samples, concurrent hazards and invalid input |
| Regression tests | `tests/test_can.c`, `tests/test_platform.c`, `tests/test_replay.c`, `tests/test_navigation.c`, `tests/test_dashboard.c` | Isolated and cross-module checks |
| Stress test | `tests/test_burst.c` | Optional queue-pressure measurements with real UDP |
| Records | [Batch 2](platform-batch2.md), [Batch 3](platform-batch3.md), [Batch 4](platform-batch4.md), [platform-report.md](platform-report.md), [platform-walkthrough.md](platform-walkthrough.md) | Historical results, current verification and teaching material |

Batch 5 added the renderer, private GPS helper header, dashboard and burst
tests, and the two consolidated documents. It revised Makefile, the GPS
writer and the platform/V2V receive path. No changes to `include/`,
`src/main.c`, `run.sh`, the public contract or Vanya's files. Generated
binaries, temporary probes and logs stay under ignored build/ and logs/ paths.

## Architecture and communication

```text
CSV -> validate and build batches -> bind two loopback endpoints -> fork
parent (sole Vehicle writer)                      sensor child
  |-- request pipe: tick + previous actual speed ----->|
  |<------------- UDP messages for this tick ---------|
  |<------------- response pipe: header + CAN --------|
  |   check counts, dispatch CAN, commit V2V expiry
  |   shared control -> navigation -> observations
  |-- next request after all parent tasks ------------>|
  |-- close request pipe -> child sees EOF -> waitpid
```

The six-byte request contains u32 tick and u16 speed in hundredths of
km/h. The eight-byte response header contains u32 tick, u16 frame count and
u16 datagram count. Each count is capped at 256. Multibyte fields are big-endian.
CAN uses a 12-byte record with two ID bytes, one length, eight zero-padded
payload slots and one XOR. The checksum excludes padding. This is a teaching
protocol over pipes, with no physical CAN bus or cryptographic authentication.

The child has no deadline while idle between requests. Once a transaction
begins, the parent shares an absolute two-second monotonic deadline across
writes, waits, partial reads and UDP. The parent may receive UDP before the
header, but buffers only a count and a pending BRAKE flag. It validates the
header, dispatches every counted frame and checks outstanding and excess
datagrams before applying the expiry. A missing item aborts the transaction.
Previously accepted CAN changes are not rolled back. End the drive on a fatal error.

## Public API and ownership

| Function | Caller contract and observed behavior |
|---|---|
| platform_start | Pass PLATFORM_INITIALIZER and a CSV path. NULL enables sensor defaults only. Invalid CSV fails before fork. Parent and child close unused endpoints. |
| platform_collect | Set tick and previous actual speed first. One call per observation. Handles the complete exchange, resets CAN quotas once and reaps the child on transport failure. |
| platform_dispatch | Validates ID, length, XOR, per-ID quota and values in order. Returns 0 for accepted, 1 for counted rejection and -1 for fatal misuse. |
| platform_stop | Closes owned descriptors, waits for exit, kills a stuck child on timeout and clears ownership. Repeated cleanup is safe. |
| platform_schedule | Validates the task array, then calls due functions in order. A task runs at first and each period thereafter. The caller advances tick. |
| route_plan | Merges the base map with closures, searches from current to (7,7) and stores both endpoints. Returns 1 for no path, clears dirty and leaves an empty path. |
| route_step | Advances one adjacent cell on ticks 5 through 70 at multiples of five with positive actual speed and a usable plan. Call only once per tick. |
| gps_write | Writes the header at 0 and 15 coordinate rows over the full schedule, including holds, to a caller-owned stream. |
| dashboard_write (shared) | Reads const Vehicle at five-second intervals. Shows state, speeds, PWM, SOC, temperatures with source ticks when old, music, fan, warning bits, route, GPS and cumulative CAN totals. Invalid samples display unavailable. |

The dashboard uses isatty on the supplied stream. A terminal receives clear,
home, color and reset codes. A file or pipe receives plain records. The current
run.sh pipes stdout through tee, so it produces plain text. For a separate
live view use a caller-owned terminal stream and keep the log stream plain.
The renderer never infers warning or control decisions from sensor values.

## Requirement and result matrix

| Requirement | Evidence from this branch | Remaining work |
|---|---|---|
| M1 process, driver and display | Real child refreshes three sample groups. Replay requests 40 and music at 0. Renderer tests verify 15 observations. | Control enters CRUISE and shared drive calls renderer. |
| M2 speed and low charge | Driver requests 90 at 10. Separate low-battery input fixture parses and replays. | Vanya's PID, warning, SOC, cap and 21% run. |
| M3 obstacle | At 20 range is 18 and 19 m with 10 m/s closing. Absence returns at 30. | Fusion, TTC boundary, braking, mute and regeneration. |
| M4 navigation | A* agrees with BFS on 4,160 start/closure pairs. CAN 0x160 closes (4,7) at 25. GPS fixture verifies all rows. | Use integrated actual speed and log no path and true final position. |
| M5 V2V | Exact five-byte BRAKE at 35 sets expiry 40. Renewal, malformed, duplicate, missing and foreign-sender cases tested. | Apply 20 km/h cap in arbitration. |
| M6 thermal and OBD | Temperature events at 45, 50, 55 and 65. Clear requests at 60 and 65. | Fan, DTC, clear authorization and ordered OBD queries. |
| M7 validation | Each default replay produced 222 accepted, 1 unknown, 1 length, 3 flood, 1 checksum and 0 value rejections. | Shared event records and end-of-drive totals. |
| Bonus CSV | Two 71-tick replays agreed on checked fields. Invalid records, numeric bounds and DROP tested. | Shared CLI selects file. |
| Bonus display | Pseudo-terminal, plain streams, all four states, six warning bits, stale timestamps, full-disk error and counters tested. | Connect renderer to shared observation phase. |
| Bonus watchdog | SPEED dropped at 10–12, timestamp held at 9, refresh at 13. | Vanya's stale-input inhibit and recovery. |

The route fixture used 1 km/h except at tick 30. It reached (0,4) before
the closure, found an 18-move replacement path and ended at (4,1), nine moves
short. An independent no-closure fixture reached (7,7) in 14 moves. Neither
fixture predicts the actual drive.

## Build and verification

Use Ubuntu, GCC, Bash, GNU Make, GNU ld for test wrappers, Valgrind and access
to IPv4 loopback and a pseudo-terminal. Run from the repository root.
`make -B test` rebuilds and runs smoke plus all five regular suites. The burst
probe is deliberately separate because packet loss depends on the host.
These are the build and verification commands used for this batch.

```bash
make -B smoke test-can test-dashboard build/test_platform build/test_replay build/test_navigation build/test_burst && bash run.sh &&
make -B build/test_can_san build/test_platform_san build/test_replay_san build/test_navigation_san build/test_dashboard_san build/test_burst_san CAN_TEST=build/test_can_san PLATFORM_TEST=build/test_platform_san REPLAY_TEST=build/test_replay_san NAV_TEST=build/test_navigation_san DASH_TEST=build/test_dashboard_san BURST_TEST=build/test_burst_san CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie'
set -e
make test
for t in can platform replay navigation dashboard; do
  ASAN_OPTIONS=detect_leaks=1 ./build/test_${t}_san
  valgrind --track-fds=yes --leak-check=full --error-exitcode=1 ./build/test_$t 2>build/b5-$t.log
done
grep -hE 'FILE DESCRIPTORS|ERROR SUMMARY|in use at exit' build/b5-*.log | cut -d' ' -f2- | sort | uniq -c
git diff --check
```

- GCC C11 with Wall, Wextra and Wpedantic emitted zero warnings. Smoke and
  run.sh passed startup checks. The planned CLI remains unavailable.
- All five suites passed normally and under combined ASan/UBSan with
  LeakSanitizer enabled. All 18 Valgrind exit summaries reported zero errors,
  zero bytes in use and only three standard descriptors. Fault-injection
  tests separately assert reaping and descriptor cleanup for killed children.
- Dashboard tests verified the read-only snapshot, scheduled time boundaries,
  actual versus target display, source timestamps, overflow-safe rejection
  total, navigation statuses and output failure on /dev/full. The walkthrough
  scratch CSV produced 89.0 C at tick 45. The GPS demo generated 16 lines.
- The restricted sandbox denied socket creation. Network and tracing checks
  ran outside it. No external network endpoint is required.

### UDP pressure experiment

Run `make test-burst` or `./build/test_burst`. The probe sends 255 messages
of the indicated size and one final BRAKE at tick 0. A missing message
returns ETIMEDOUT, fails the probe and leaves expiry unset. The measured
SO_RCVBUF was 425,984 bytes despite requesting 1 MiB.

| Payload bytes | Original receive after header | Concurrent drain, three normal runs |
|---|---|---|
| 5 | Passed | 3/3 passed |
| 4,096 | Timed out | 3/3 passed |
| 65,507 | Timed out | 3/3 timed out |

`ASAN_OPTIONS=detect_leaks=1 ./build/test_burst_san` also exited 1 on the
largest burst with no sanitizer diagnostic. Running
`valgrind --track-fds=yes --leak-check=full --error-exitcode=99 ./build/test_burst`
completed all sizes once with zero memory errors. Timing changes under
instrumentation affect UDP delivery. The 256-item protocol bound is not a
delivery guarantee. The largest batch carries about 16.7 MB and can overrun
the host queue. No deadline extension, silent loss or fabricated acceptance
was introduced.

## Integration checklist for Vanya and the shared drive

1. Keep one main and one drive_run. Validate finite initial SOC in [0,100].
   Use fresh VEHICLE_INITIALIZER and PLATFORM_INITIALIZER. Supply
   `scenarios/default.csv` explicitly for the mission timeline. Open fresh
   GPS and event streams after platform_start to avoid child inheritance.
2. For ticks 0 through 70 set v.tick, clear v.clear_requested and call
   platform_collect once. The child samples previous actual speed. Driver intent
   persists. A speed frame updates only sensors.speed_kmh.
3. Run control_watchdog, control_thermal, control_fusion, control_arbitrate
   and control_step in that order every tick. Tick 0 has no integration.
   Refresh speed and charge warnings after integration. The platform supplies
   expiry, inputs and requests. Control owns targets, state, PWM and faults.
4. If route.dirty call route_plan before moving. Handle 1 as an event and
   retry on map change. Schedule route_step once with first 5, period 5.
   At 60 query OBD speed, coolant, SOC and faults in order.
5. Record events and analytics each tick. At multiples of five including 0
   and 70 call dashboard_write and gps_write, checking errors. For individual
   rejection details coordinate event_write at dispatch time. Counter deltas
   alone cannot reconstruct the order of rejected frames.
6. Stop on transport or required output failure. Report component, tick and
   errno on stderr, command safe zero output, close files, platform_stop and
   control_free_faults on all exits. Report completion only after successful
   teardown and check the final cell separately.
7. Update the shared Makefile source list and foundation-only smoke expectations
   when connecting the drive. Then test the default run and
   `bash run.sh --soc 21 --scenario scenarios/low-battery.csv`, simultaneous
   faults, output equality, child failure and real GPS/event logs together.

## Assumptions and evidence boundaries

The [CSV notes](platform-batch3.md) document the optional header, exact fixed
point, last held sensor update, literal UDP text and DROP rules. The map
uses rows downward, columns rightward and a blocked start or goal is treated
as unreachable. The 2-second transport limit excludes idle parent work.
Batch 2 and 3 notes are historical. CSV, socket handling and early UDP drain
supersede their original limitations. Educational CAN and connected UDP do
not provide authentication. There is no hard real-time or safety guarantee.
