# Scenario replay and V2V

Batch 3 supersedes the CSV, UDP and idle-time limitations in the Batch 2 notes.
Run `make test-replay` from the project root with IPv4 loopback available.
The harness calls platform_start with a file path. NULL still means sensor
heartbeats only. The foundation executable does not yet run a drive.

| Fixture under scenarios/ | Purpose |
|---|---|
| default.csv | Full documented input timeline. The shared drive owns OBD queries at 60. |
| low-battery.csv | Sustained driver demand for the separate 21% start. |
| sensor-failure.csv | Drop speed at ticks 10 through 12, refresh at 13. |
| combined-faults.csv | Concurrent obstacle, V2V, heat, missing temperature and clear requests. |
| malformed.csv | Reject column 8 before allocating transport resources. |

After shared CLI integration, use
`bash run.sh --soc 21 --scenario scenarios/low-battery.csv`.
SOC is a CLI setting. No CSV event changes it. The current foundation rejects
these options. Battery discharge, speed caps and fault decisions remain untested.

## Grammar decisions

- Optional exact first line `tick,event,args`. Headerless files, LF, CRLF,
  a final line without newline and an empty event list are accepted.
  Blank records, comments, quoting, embedded commas, control characters and
  non-ASCII bytes are rejected. UDP takes nonempty printable literal text
  with spaces preserved, up to 65507 bytes. No escape sequences are interpreted.
- Ticks are unsigned decimal digits. Numeric arguments use decimal digits
  with optional sign and an optional fractional part for scaled measurements.
  Negative signs require signed fields. No exponent notation. Precision must
  match the wire units exactly, allowing extra trailing zeroes.
- Validation builds tick batches before fork. Discrete frames and UDP messages
  retain file order within their own transport. UDP goes out before the header.
  Last RANGE and TEMP values persist and produce one heartbeat per group after
  discrete events. DROP suppresses a heartbeat for one tick and preserves updates.
  Explicit attacks still emit their records. FLOOD replaces the regular speed
  heartbeat with eight copies. XOR corrupts a separate speed record.
- The default keeps music requested after tick 10, resets absent range to zeros,
  and holds unchanged temperatures at their most recent values.
- Connected ephemeral loopback sockets restrict delivery to the child sender.
  The parent counts malformed payloads but only exact BRAKE renews the exclusive
  expiry tick. Missing datagrams time out. Surplus datagrams fail the transaction.
  The two-second deadline starts with the transaction, excluding idle parent work.

## Verification commands

```bash
make -B smoke build/test_platform build/test_replay test-can
bash run.sh
make -B build/test_can_san build/test_platform_san build/test_replay_san \
  CAN_TEST=build/test_can_san PLATFORM_TEST=build/test_platform_san \
  REPLAY_TEST=build/test_replay_san \
  CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie'
undefined
git diff --check
```

GCC emitted no warnings. Smoke and run.sh reported foundation startup only.
An initial restricted run failed at the pipe fault-injection assertion after
UDP initialization was added. The same platform binary passed with loopback
access. Final CAN, platform and replay runs passed normally and under ASan,
UBSan and LeakSanitizer outside the restricted sandbox. Valgrind produced
15 exit summaries with zero errors and zero bytes in use. Each fourth descriptor
was Valgrind's own log alongside the standard three. Forced termination cases
use parent-side waitpid and descriptor assertions. Git diff whitespace check passed.

Two default replays each covered ticks 0 through 70 with 222 accepted records
and six rejections (one unknown, one length, three flood, one checksum).
The fixture supplies measured speed from the tick for reproducibility.
The tick-35 datagram set expiry to 40. Tests also exercised renewal, unrelated
senders, malformed payloads, 256 small datagrams, injected loss and duplication.
Large bursts can exceed the OS receive queue and trigger the missing-packet
timeout. Maximum-size bursts were not tested. No vehicle drive was executed.
