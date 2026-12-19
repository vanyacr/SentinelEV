# Navigation and GPS verification

The shared drive should call route_plan after inputs and control whenever
route.dirty is set, before the scheduled route_step for that tick. On a
return of 1, record no path and hold until the next map change. A return of
-1 is fatal. The planner merges the base map with existing closures and treats
a blocked start or goal as unreachable. Each plan starts from route.current.
Register route_step once with first 5 and period 5. Call gps_write after
movement on an output stream opened for a new drive, including tick 0 for
the header and initial observation. The caller owns and closes the stream.

## Reproduction

Run from the repository root on Linux with IPv4 loopback available.
The test-navigation target uses a temporary file. The explicit export below
writes test fixture data to logs/gps.csv and replaces that file if present.

```bash
make -B smoke test-can build/test_platform build/test_replay build/test_navigation && bash run.sh &&
make -B build/test_can_san build/test_platform_san build/test_replay_san build/test_navigation_san CAN_TEST=build/test_can_san PLATFORM_TEST=build/test_platform_san REPLAY_TEST=build/test_replay_san NAV_TEST=build/test_navigation_san CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie'
./build/test_navigation logs/gps.csv
undefined
git diff --check
```

## Observations

- route_plan matched an independent breadth-first search on all 64 start
  cells with no added closure and with each of 64 single closures, 4160
  cases. Repeating each plan produced identical paths. Invalid coordinates
  returned EINVAL. Isolating the origin returned 1 with an empty route.
- The initial 14 moves follow row 0 to column 7 and then column 7 to row 7.
  With positive fixture speed and no closure, route_step reached (7,7) at
  tick 70. Planning at the goal returned a one-cell path.
- The separate default.csv replay exercised the child process, CAN 0x160
  dispatch and the dirty flag. The fixture supplied 1 km/h except at tick
  30 when it supplied zero. At tick 25 the vehicle was at (0,4) before
  movement. The closure at (4,7) produced this 18-move path.

```text
(0,4) (0,3) (0,2) (0,1) (0,0) (1,0) (2,0) (2,1) (3,1) (4,1)
(5,1) (6,1) (6,2) (6,3) (6,4) (6,5) (7,5) (7,6) (7,7)
```

- gps_write produced the expected header and 15 rows with four decimal
  places. Ticks 25 and 30 both recorded (0,3). The fixture ended at (4,1)
  at tick 70 with nine moves remaining. It did not reach the goal.
- An initial sandboxed navigation run failed at platform_start. The same
  test passed outside the sandbox with loopback access. The foundation
  smoke and run.sh checks still only exercise startup. Integrated vehicle
  movement, shared event logging and the actual drive remain untested.
- GCC emitted no warnings. All four suites passed normally and under ASan,
  UBSan and LeakSanitizer. Valgrind reported no errors. The initial navigation
  child inherited a temporary file and 472 reachable bytes. Opening the
  GPS stream after platform_start fixed this. Rebuilt and repeated the
  export, sanitizer run and `valgrind --track-fds=yes --leak-check=full --error-exitcode=1 ./build/test_navigation`.
  Both processes exited with zero bytes in use and only three standard
  descriptors. The other suites showed only standard descriptors and the
  Valgrind log. Git whitespace check passed.
