# Control branch verification

Run `make test-control` on Ubuntu from the project root. The fixture in tests/test_control.c supplies samples directly to Vehicle. It invokes the five control callbacks in contract order and rounds speed feedback to the CAN resolution. The 21% test sets the initial charge directly. The 71-tick test uses the default 80%.

| Requirement | Functions | Test and observed result |
|---|---|---|
| M2 | control_arbitrate, control_step, pid_duty | test_pid_bms passed. The 21% run crossed below 20% on tick 2 and targeted 30 km/h on tick 3. Both saturation limits froze the integral. |
| M3 | control_fusion, control_step | test_fusion passed. The initial 18.2 m and 1.82 s triggered braking. Losing 31 km/h restored 0.62 percentage points. Exactly 2 s released the brake. |
| M6 | control_thermal, control_free_faults, control_obd | test_priority, test_fault_list and test_obd passed. Fan hysteresis, hot refusal, clear at 60°C, unrelated codes and all four responses matched expectations. |
| Priority | control_arbitrate | test_priority passed with concurrent battery, obstacle, V2V and low-charge flags. The V2V cap expired at tick 40. |
| Watchdog | control_watchdog | test_watchdog passed. Missing, nonfinite, future and three-tick-old samples inhibited motion. Fresh samples restored control. Stale battery data could not authorize a clear. |
| Control replay | All callbacks | test_timeline passed for ticks 0–70. Braking and mute ended at 30, the hot fault persisted at 60 and motion resumed at 65. |

## Reproduction

The following commands passed in Ubuntu WSL2. The startup binary still runs only the shared initialization check.

```bash
make -B smoke test-control
bash run.sh
gcc -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude -Wall -Wextra -Wpedantic -Werror -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie tests/test_control.c src/control.c -lm -o build/control_san
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./build/control_san
```

GCC reported no warnings. AddressSanitizer with leak detection and UndefinedBehaviorSanitizer reported no findings. Valgrind was unavailable. Allocation failure was not injected.

## Shared integration remaining

The caller must clear the one-shot clear_requested before collecting each batch. After control_thermal succeeds, a clear request with WARN_BATTERY still set indicates a denied battery clear for the shared event recorder. Call control_free_faults on every exit. CLI parsing, transport, real scheduling, event recording and dashboard integration remain outside this test. No partner modules are required.
