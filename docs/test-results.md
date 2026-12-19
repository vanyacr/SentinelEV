# Verification record | integration/final

## Environment and reproduction

Linux x86-64, GCC 11.4.0, C11, POSIX.1-2008, GNU Make, Bash and Valgrind 3.18.1.
Run in a writable Ubuntu checkout with loopback sockets, fork, pseudo-terminals
and tracing available. The initial sandbox denied socket creation with
"Operation not permitted". The same application and tests ran successfully
with local networking and tracing enabled.

```bash
make -B smoke
bash run.sh
bash tests/verify.sh
./run.sh --soc 21
./run.sh --scenario scenarios/combined-faults.csv --soc 19
./run.sh --scenario scenarios/priority.csv --soc 19
./run.sh --scenario scenarios/thresholds.csv --soc 20
./run.sh --scenario scenarios/no-path.csv
./run.sh
```

The smoke test checks a real default run. Each integration invocation uses an
isolated working directory. The last command restores the standard baseline
outputs. The submission stores the baseline transcript, GPS and events under
logs/. Copy the package before rerunning if preserving its evidence.

## Counts and outcomes

| Check | Observed |
|---|---|
| Warning build | 0 warnings with -Wall -Wextra -Wpedantic. The instrumented rebuild also used -Werror. |
| Integrated smoke | Pass in normal and instrumented configurations |
| Regular C executables | 6 of 6 passed in both configurations |
| Shell integration groups | 16 of 16 passed in both configurations |
| ASan, UBSan, LeakSanitizer | No diagnostic with leak detection enabled and recovery disabled |
| Valgrind | Nine invocations, 25 exit summaries. Zero errors and zero bytes in use. Only three standard descriptors at each reported exit. |
| Repeated baseline | Transcript, ordered events and GPS matched byte for byte |
| ANSI live | 15 terminal screens, all three plain output files identical to normal mode |
| UDP pressure | Two payload sizes succeeded. Maximum-size burst timed out. Separate nonzero stress result below. |

Counts are executable suites and named groups. Assertions and repeated runs
are not added to inflate the total. Terminated test children are checked by
the parent's waitpid assertions, separately from normal Valgrind exit summaries.
The nine Memcheck invocations cover the six C executables and actual default,
21% and combined-fault drives. tests/verify.sh contains the exact flags and
writes diagnostics under build/ and build/memcheck-drive/build/.

## Regular C suites

| Target | Direct evidence |
|---|---|
| test-control | PID and anti-windup, SOC bounds, sensor fusion, regeneration, arbitration, thermal thresholds, fault list, OBD, stale inputs and control timeline |
| test-can | Wire bytes and round trips, all six IDs, signed extremes, rejection precedence, independent quotas and unchanged rejected state |
| test-platform | Fork and pipe failures, partial transfer, interrupts, EOF, tick/count mismatch, absolute timeout, scheduler order, descriptor reuse and reaping |
| test-replay | Validation, held sensor groups, DROP, attack totals, duplicate and missing UDP, sender and length checks, repeated 71-tick observations |
| test-navigation | BFS comparison for 4,160 cases, deterministic paths, arrival and no path, closure, movement and GPS. The isolated speed fixture ends at (4,1). |
| test-dashboard | Initial and populated views, four states, stale and invalid samples, terminal vs file, counter widths and failed output |

## End-to-end groups in tests/integration.sh

| # | Stimulus | Observed pass condition |
|---|---|---|
| 1 | Default startup | 40 requested, music on, 71 ordered decisions, 15 plain dashboards and 15 GPS rows |
| 2 | Demand change | 85.33% PWM at 1, 100% at 10, overspeed active at 19 |
| 3 | Closing obstacle | 18.20 m, 1.8200 s, +0.5 SOC points and mute at 20, release at 30 |
| 4 | Closure | New 18-move route from (0,4), hold at 25, final (2,1) after 11 moves |
| 5 | Exact BRAKE | Target 20 through 39, restored 90 at 40 |
| 6 | Temperature and diagnostics | Fan transitions at 45/50, stop at 55, denied clear and four OBD responses at 60, accepted at 65 |
| 7 | Malformed records | Exact order of unknown, length, three flood, checksum. 222 accepted and 6 rejected. |
| 8 | Same file replay | All three streams match |
| 9 | 21% starting SOC | 19.8889 at tick 2, next target 30. V2V temporarily wins. Separate low-battery fixture also limits at 3. |
| 10 | Three speed drops | STOPPED with zero PWM at 12 and CRUISE at 13 |
| 11 | Combined faults with 19% | Mask 0x1e at 20, stale 0x3e at 23, denied clear, BRAKE at 25 |
| 12 | Priority fixture at 19% | STOPPED, BRAKE, cap 20, cap 30 in that order |
| 13 | Thresholds at 20% | TTC 2.0000 vs 1.9990, nonpositive closing, fan boundaries, thermal latch and safe clear |
| 14 | Goal closure | No path, no moves and no arrival claim |
| 15 | Invalid inputs | Rejected nonfinite, out-of-range, malformed, duplicate and missing inputs |
| 16 | GPS output to /dev/full | Failure reported before summary |

## Live and stress experiments

```bash
bash run.sh >build/final-output
cp logs/events.log build/final-events
cp logs/gps.csv build/final-gps
script -qec 'bash run.sh --live' build/live.capture >/dev/null
grep -c 'SentinelEV  |' build/live.capture
cmp build/final-output logs/output.log
cmp build/final-events logs/events.log
cmp build/final-gps logs/gps.csv
make -B build/test_burst
./build/test_burst
```

The terminal capture contained the ANSI clear sequence. The stress executable
returned 1. At a 425,984-byte receive buffer, 255 messages of 5 or 4,096 bytes
plus the final BRAKE succeeded. At 65,507 bytes each, delivery timed out.
This is an unresolved best-effort UDP limitation. The failing transaction
does not activate the pending command. The suite does not certify hard
real-time response, physical vehicle behavior or reliability under arbitrary
network load. DTC allocation failure was not injected.
