# SentinelEV platform lab and viva

Start in the repository root on Ubuntu with GCC, GNU Make, Bash and IPv4 loopback.
The goal is to trace **one observation from CSV to display**. The shared drive
is pending. Each demonstration below uses a real test executable or the
foundation startup check. See the [verification report](platform-report.md)
for what each one proves.

## A 30-minute code walkthrough

| Minutes | Open these files | What to do and say |
|---|---|---|
| 00–03 | [vehicle.h](../include/vehicle.h), [platform.h](../include/platform.h) | Find Vehicle, Sample, Platform and their initializers. Follow three different speeds. The driver requests one, control chooses a target and the simulated plant produces actual speed. A sample has a value, a tick and a validity bit. Tick 0 can be a real sample. |
| 03–06 | [default.csv](../scenarios/default.csv), [scenario.c](../src/scenario.c) | Trace tick 20 through parse, event and finish. RANGE takes 1, 18, 19 and 10. The two distances become 1800 and 1900 cm and closing becomes 1000 cm/s. finish appends the held sensor groups on subsequent ticks. A DROP skips just that transmission. |
| 06–10 | [platform.c](../src/platform.c), [ipc.c](../src/ipc.c) | Draw two one-way pipes. Trace platform_start, fork and the close calls in each process. Follow platform_collect into sensor_loop and receive_batch. At tick 16 with actual 46.60 km/h the request bytes are 00 00 00 10 12 34 in hex. 4660 decimal is 0x1234. Show why transfer advances its buffer pointer and keeps the same end time. |
| 10–14 | [can.c](../src/can.c), [test_can.c](../tests/test_can.c) | Draw the 12 bytes. For the tick-0 driver command the first six bytes are 01 00 03 0F A0 01. The remaining five data slots are zero and XOR is AC. Walk through the rule table, checksum and driver callback. Count eight speed records at 16, crossing out the last three. |
| 14–17 | [v2v.c](../src/v2v.c), [test_replay.c](../tests/test_replay.c) | Point out the connected loopback sockets. v2v_pending can drain UDP before the pipe header. receive_one checks MSG_TRUNC. Try predicting BRAKE followed by a newline. It counts toward the batch but does not renew the cap. Show why tick 35 expires at 40. |
| 17–20 | [scheduler.c](../src/scheduler.c), [test_platform.c](../tests/test_platform.c) | Use a task with first 5 and period 5. Evaluate ticks 0, 4, 5, 6 and 10. Show table validation and early return on callback failure. Contrast the simulation tick with the monotonic transport deadline. |
| 20–24 | [navigation.c](../src/navigation.c), [test_navigation.c](../tests/test_navigation.c) | Trace best_open. Cost is moves already made, Manhattan distance is the estimated remainder. Follow parent links backward. Mark (4,7) blocked at tick 25 and start the new search at (0,4) in the fixture. Show the independent BFS queue and compare distances. |
| 24–27 | [gps.c](../src/gps.c), [dashboard.c](../src/dashboard.c) | Convert (4,1) into 12.9360, 77.5345. Explain integer ten-thousandths. Inspect the timestamp on an old temperature sample and the unavailable label on an invalid one. Compare terminal output to a pipe. |
| 27–30 | [Makefile](../Makefile), [platform.c](../src/platform.c), [report](platform-report.md) | Find the actual sources for each test. Explain how closing the request writer ends the child loop, why waitpid is needed and how timeout cleanup works. Finish by distinguishing verified inputs from control decisions still awaiting integration. |

## Ten-minute demo

1. **0–1 min.** Run `git branch --show-current`, `make -B smoke` and `bash run.sh`.
   Expect the explicit foundation message. The argument rejection is intentional.
2. **1–3 min.** Run `make test-can test-platform`. Show the assertion for
   `p.seen[1] == 8` and the pipe tests. Explain the two-second trickled
   header test while it runs.
3. **3–5 min.** Open `scenarios/default.csv`. Run `make test-replay`.
   Show the assertions in replay for 222 accepted frames, six rejections
   and expiry at 40. The printed pass line summarizes assertions. The loss
   and idle tests deliberately wait a few seconds.
4. **5–7 min.** Run `make test-navigation`. Both paths appear on stdout.
   To inspect fixture GPS without replacing drive logs, run
   `./build/test_navigation build/demo-gps.csv`, then
   `wc -l build/demo-gps.csv` and `cat build/demo-gps.csv`. Expect 16 lines
   including the header. Point out the repeat at 30 and final cell (4,1).
5. **7–9 min.** Run `make test-dashboard`, then
   `./build/test_dashboard --preview` directly in a terminal and again as
   `./build/test_dashboard --preview | cat`. The preview reads the initialized
   Vehicle. It shows no temperature readings before collection. The automated
   tests use separate explicit values to exercise all four states, muted
   audio, simultaneous warning bits, counters and a pseudo-terminal.
6. **9–10 min.** Pick one prediction below. Explain what the parent receives
   and which results need control integration. Show the stress results in the
   report. Do not present the fixture CSV as a completed trip.

## Surprise inputs and predictions

Use a scratch copy of a scenario and keep tick order. These are predictions
unless a test is cited. The foundation CLI cannot replay arbitrary files yet.
For an executable experiment without editing tracked sources, use the following
in the root after `make test-replay`. This isolated probe calls the platform
API directly. The regular replay test uses fixed fixture names.

```bash
cat > build/try-input.c <<'C'
#include "platform.h"
#include <stdio.h>
int main(int argc, char **argv)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    if (argc != 2) return 2;
    if (platform_start(&p, argv[1]) < 0) { perror("start"); return 1; }
    for (v.tick = 0; v.tick <= LAST_TICK; ++v.tick) {
        v.clear_requested = false;
        if (platform_collect(&p, &v) < 0 || dashboard_write(&v, stdout) < 0) {
            perror("fixture");
            platform_stop(&p);
            return 1;
        }
    }
    return platform_stop(&p) < 0;
}
C
gcc -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L -Iinclude \
  build/try-input.c src/platform.c src/ipc.c src/can.c src/scenario.c \
  src/v2v.c src/dashboard.c -o build/try-input
cp scenarios/default.csv build/try.csv
sed -i 's/^45,TEMP,95 25$/45,TEMP,89 25/' build/try.csv
./build/try-input build/try.csv | grep -A2 't=45 s'
```

This isolated input probe leaves state, target, actual speed, fan, warning
bits and SOC at startup defaults. It performs no planning or control.
Look for 89.0 C in the coolant field. It cannot demonstrate fan actuation.

| Change in scratch scenario or test | Predicted observation |
|---|---|
| Replace the first command with `0,DRIVER,40.01 1` | The driver request becomes 40.01. Actual speed and target need control. |
| Try `0,DRIVER,40.001 1` or `71,CLEAR,1` | Validation returns EINVAL before fork. |
| Put two DRIVER lines at tick 0 | Both reach CAN in order. Last accepted request wins within the per-ID quota. |
| Replace tick 20 with `20,RANGE,1 20 20 10` | Inputs imply 2.00 s TTC under the agreed fusion model. The strict threshold predicts no obstacle brake at equality. This is a control prediction. |
| Use `20,RANGE,1 18 19 -2` | Negative closing speed decodes correctly. The contract calls for invalid TTC. |
| Change the closure to `25,CLOSE,7 7` | The goal is blocked. route_plan returns 1 with an empty path. |
| Replace the tick-35 text with `BRAKE ` including the space | Six bytes are consumed and rejected. No new expiry. |
| Add `38,UDP,BRAKE` after tick 35 | Expiry becomes 43. Tick 42 is active and 43 is inactive. |
| Drop SPEED at 10, 11 and 12 | Last update remains 9. The control watchdog should inhibit at age 3 on tick 12. |
| Use `55,TEMP,78 60` | The agreed battery latch threshold is strictly above 60. No new latch is expected from this reading alone. |
| Inject `15,ATTACK,FLOOD` on a tick with no other speed attacks | Eight speed records replace the normal refresh. Five pass, three count as floods. |

## 30 viva questions and answers

1. **Who changes Vehicle?** Only the parent. The child has a separate address space after fork and sends bytes.
2. **Why two pipes?** One carries parent requests, the other child batches. Each has a single writer and reader.
3. **Why close unused ends?** A stray writer prevents the reader from seeing EOF when the real writer closes.
4. **What is in a request?** Four big-endian tick bytes and two bytes of previous actual speed rounded to hundredths of km/h.
5. **How does a tick finish?** The header gives frame and datagram counts. All announced items must be consumed, including rejections. Both zero means the header suffices.
6. **Why retry partial transfers?** A read or write may finish fewer bytes than requested. transfer continues from the first unprocessed byte.
7. **What if a signal interrupts a wait?** EINTR retries use the original absolute deadline, so interruptions cannot extend the transaction indefinitely.
8. **Why CLOCK_MONOTONIC?** Changes to system date or UTC do not move this deadline. Vehicle decisions still use ticks.
9. **How is a broken request pipe handled?** ipc_write blocks SIGPIPE temporarily, handles EPIPE, consumes a newly pending signal and restores the mask.
10. **What prevents zombie processes?** platform_stop closes endpoints and reap calls waitpid. Failed sessions terminate and reap remaining children.
11. **Why encode 12 bytes explicitly?** Struct padding and host byte order can differ. The record fixes two ID bytes, one length, eight slots and one XOR.
12. **What does XOR cover?** Both ID bytes, length and exactly the declared payload. Unused slots must independently be zero.
13. **Does XOR authenticate senders?** No. It is an educational integrity check. Compensating bit changes can preserve XOR.
14. **How does dispatch select a callback?** It searches six FrameRule entries and calls the matching function pointer after validation.
15. **Which rejection wins for an unknown ID and invalid length?** Unknown ID. Exactly one outcome is counted.
16. **Does an invalid value consume flood quota?** Yes, if the ID, length and checksum passed. A bad XOR does not.
17. **Why three flood rejections at 16?** FLOOD emits eight speed frames and replaces the normal one. The per-ID threshold is five.
18. **Why send a valid sample at 17?** Rejecting the corrupted record should still leave a fresh speed observation.
19. **How are CSV numbers kept exact?** number accumulates decimal digits in fixed-point units and rejects overflow and excess nonzero fractional digits.
20. **How does DROP differ from a zero reading?** DROP preserves the previous timestamp. A real zero updates the sample and marks it valid.
21. **Why connect a UDP socket?** Binding to loopback limits the interface. Connecting the two ephemeral endpoints restricts delivery to the expected peer.
22. **Why inspect MSG_TRUNC?** A larger payload might begin with BRAKE. A five-byte receive buffer alone cannot distinguish that prefix from an exact command.
23. **Why read UDP before the pipe header?** The child sends UDP first. Early draining frees queue space. The parent checks the announced count before committing expiry.
24. **Who limits speed after BRAKE?** The platform sets v2v_until. Vanya's arbitration applies the cap while tick is below that value.
25. **How does a periodic task become due?** Require tick at least first and a zero remainder for (tick − first) divided by period. Zero period is invalid.
26. **Why is Manhattan distance useful?** One legal move changes one coordinate by one. Ignoring obstacles gives a lower bound on remaining steps.
27. **How are A* ties resolved?** Expand right, down, left, up. best_open selects the lowest cost plus heuristic, then the earliest insertion order.
28. **What happens on closure?** The handler sets blocked and dirty. The next route_plan starts at current and can return 1 if no path exists.
29. **Why exactly 15 GPS rows?** Inclusive observations at 0 through 70 in steps of five give 14 intervals plus the initial row. A stationary position repeats.
30. **How does the dashboard avoid terminal codes in logs?** isatty checks the supplied stream descriptor. Pipes and files receive plain text. run.sh uses tee, so its stdout path is plain.
