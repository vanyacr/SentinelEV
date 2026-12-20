# SentinelEV

A two-process C11 electric vehicle simulation for the Wipro Automotive SmartEV Challenge.
Vaishnavi Mudhole and Vanya integrate CAN-style sensor input, vehicle control, fault
handling and A* navigation over 71 observations. Educational software only.
Do not use this model to control a real vehicle.

## Run on Ubuntu or WSL2

Use Bash, GCC, GNU Make, GNU binutils, standard Linux command-line tools and a writable working directory. Allow IPv4 loopback, pipes and fork. The test suite uses a pseudo-terminal and /dev/full. Valgrind is optional for deeper checks.

```bash
make all
./run.sh
./run.sh --live
./run.sh --soc 21
./run.sh --scenario scenarios/sensor-failure.csv
./run.sh --scenario scenarios/combined-faults.csv --soc 19
./run.sh --scenario scenarios/priority.csv --soc 19
./run.sh --scenario scenarios/thresholds.csv --soc 20
./run.sh --scenario scenarios/no-path.csv
```

The default is scenarios/default.csv with 80% SOC. --soc accepts finite numbers
in [0,100]. --scenario requires a readable path. Each option may appear once.
Unknown, duplicate and malformed options fail. The binary runs from the repository
root. The wrapper changes to that root, builds and captures stdout. An invalid
scenario fails before fork. Check the exit code before using logs from any run.

- Normal mode prints a transcript. In an interactive terminal --live displays
  15 ANSI screens about a second apart and keeps a plain transcript. Without a
  terminal the wrapper falls back to plain output. Wall time only paces the view.
- logs/output.log contains the most recent wrapper transcript. The previous
  transcript moves to logs/previous.log. logs/events.log contains every decision,
  transition, rejection and route change. logs/gps.csv contains the header and
  15 samples. Runs share file names, so run one drive per working directory.
- The default simulation ends at (2,1) after 11 moves. The route is incomplete.
  Completion of the observation loop is separate from arrival at (7,7).

## Test

```bash
make -B smoke
make -B test
bash tests/verify.sh
```

The verification script rebuilds all regular suites with ASan, UBSan and leak
detection and runs Memcheck if installed. Details are in [test results](docs/test-results.md).
Individual targets are test-control, test-can, test-platform, test-replay,
test-navigation, test-dashboard and test-integration. The separate
`make test-burst` is a host-dependent UDP pressure experiment. A maximum-size
burst may time out and return nonzero. No network beyond loopback is needed.
`make clean` removes the normal executables. Instrumented artifacts remain under build/.

## Change an input

Copy a scenario, edit its values and replay the copy. Keep ticks ordered from
0 through 70. The optional header is exactly `tick,event,args`. Use printable
ASCII, no quotes or extra commas, one event per line. Preserve the order of
discrete events within a tick. Measurements must fit their wire precision.

| Event | Arguments |
|---|---|
| DRIVER | Requested km/h to hundredths, music 0 or 1 |
| RANGE | Presence 0 or 1, LiDAR and camera metres, signed closing m/s, all measurements to hundredths |
| TEMP | Coolant and battery Celsius to tenths |
| CLOSE | Row and column from 0 to 7 |
| CLEAR | 1 |
| UDP | Literal text. Only the five bytes BRAKE activate V2V. |
| ATTACK | UNKNOWN, LENGTH, FLOOD or XOR |
| DROP | SPEED, RANGE or TEMP for that tick |

RANGE and TEMP hold their last values and refresh every tick. DROP suppresses
the corresponding heartbeat for one tick. Driver intent persists. The charge
starting value comes from the CLI. See [the contract](INTERFACE_CONTRACT.md)
for wire fields, arbitration and errors.

## Documentation

- [Technical report and traceability](docs/technical-report.md)
- [Walkthrough and viva](docs/viva-guide.md) and [ten-minute demo](docs/demo.md)
- [Individual contributions](docs/contributions.md)
- [Platform report](docs/platform-report.md) and [control report](docs/control-tests.md)

The original project brief, foundation contract and earlier branch reports are
retained as historical records. Their startup-only statements refer to the earlier
milestones. Use this README and the final reports for the integrated application.

## Optional graphical cockpit

For a fresh checkout on Ubuntu or Ubuntu under WSL2, run these commands from
your home directory. Use a new folder so an existing checkout stays untouched.

```bash
sudo apt update
sudo apt install -y git build-essential bash
git clone --single-branch --branch feature/final-polish https://github.com/vanyacr/SentinelEV.git SentinelEV-final
cd SentinelEV-final
bash dashboard.sh
```

Keep the terminal open and visit [the local cockpit](http://127.0.0.1:8787/) in
Chrome or Edge on the same laptop. If that port is busy, run
`PORT=8790 bash dashboard.sh` and open http://127.0.0.1:8790/.
Stop with Ctrl+C. For later runs use `bash dashboard.sh` from the checkout.
Node and browser automation packages are only needed for optional browser tests.
The default ECU run opens paused at tick zero. **Run ECU** executes a fresh drive.
Play, pause and seeking affect recorded playback only. The browser needs no
internet connection. The original `bash run.sh` remains independent.

See the [dashboard guide](dashboard/README.md) and [Monday demo](dashboard/MONDAY.md).

### Presentation preparation

1. [Project study guide](PROJECT_STUDY_GUIDE.md) covers architecture, missions, source and results.
2. [Viva and surprise round](VIVA_AND_SURPRISE_GUIDE.md) contains 40 answers and 15 executable examples.
3. [Presentation guide](PRESENTATION_GUIDE.md) includes ten-minute and five-minute scripts and a revision sheet.

In the browser use **Help** for the glossary and **Guide** to jump to observed events.
For detailed source references and earlier checks see [presentation notes](docs/presentation/VERIFICATION.md).
