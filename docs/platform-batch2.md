# Batch 2 verification

Use PLATFORM_INITIALIZER and platform_start(&p, NULL) for sensor-only operation.
The child echoes rounded actual speed and refreshes absent range and 25°C
temperatures. CSV paths and nonzero in-range datagram counts fail with ENOTSUP.
No UDP socket is opened. The shared drive must clear one-shot requests before
collection and handle fatal errors, diagnostics and safe output. A failed
collection ends the session. Previously dispatched records are not rolled back.
The child also times out if the parent leaves it waiting for a request for
two seconds. The scheduler accepts an empty table and validates periods and
callbacks before running tasks.

| Command | Expected and observed |
|---|---|
| `make -B smoke test-can test-platform` | Warning-free GCC build, startup expectations, CAN regression and platform assertions passed. |
| `bash run.sh` | Foundation only, no missions executed. |
| `make -B build/test_platform_san PLATFORM_TEST=build/test_platform_san CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie'` | Instrumented test built. |
| `ASAN_OPTIONS=detect_leaks=1 ./build/test_platform_san` | Passed outside tracing sandbox, no sanitizer diagnostics. |
| `valgrind --track-fds=yes --leak-check=full --error-exitcode=1 ./build/test_platform` | Final exit summaries showed zero errors, zero bytes in use and only standard descriptors. |

The lifecycle test exercises platform_start, platform_collect and platform_stop
for 71 observations, 213 accepted frames, failed pipe creation and fork, child
death, reaping and descriptor reuse. Independent peers cover empty, mixed and
256-record batches, invalid counts, tick mismatch, truncated and surplus data,
and a trickled header that must time out in 1.9 to 3 seconds. The transfer test
uses a signal and a 1 MiB pipe transfer. Scheduler assertions check task order,
tick boundaries, invalid tables and failure propagation. Fault injection uses
GNU ld wrappers only in the test binary.

Initial compilation failed on a test enum collision with SLOW, resolved by
renaming the test case. Initial Valgrind descriptor tracking found test peers
exiting with pipes open. Explicit closes fixed the normal peer exits.
Forced child termination is checked by waitpid assertions. No full drive,
CSV, UDP, control integration or live dashboard was tested.
