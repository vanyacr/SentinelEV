# SentinelEV graphical cockpit

An offline viewer for completed SentinelEV drives. The C program runs to completion
before playback starts. The timeline and charts can inspect the entire recording.
The display clock never changes an ECU decision.

## Install and run

On Windows, install Ubuntu under WSL if needed with `wsl --install -d Ubuntu`
from administrator PowerShell and follow the Windows restart and account prompts.
In Ubuntu, install the build tools once while online.

```bash
sudo apt update
sudo apt install build-essential bash
cd ~/projects/SentinelEV
bash dashboard.sh
```

Open http://127.0.0.1:8787/ in a recent Edge or Chrome window on the same computer.
Keep the Ubuntu terminal open. Ctrl+C stops the server. No browser packages,
cloud accounts, CDN or database are needed. Launch the dashboard from the script.
Opening index.html as a local file cannot execute the ECU.

### Copy to Vanya's laptop without GitHub

Run this command from the project root to package the committed release. Copy the resulting archive to the other laptop's Windows Downloads folder.

```bash
mkdir -p build
git archive --prefix=SentinelEV/ -o build/SentinelEV-release.tar.gz HEAD
```

On the second laptop, install the tools above, then extract into a **new** directory.
Replace WINDOWS_USER with that laptop's Windows account folder.

```bash
mkdir ~/sentinel-demo && cd ~/sentinel-demo
tar -xzf /mnt/c/Users/WINDOWS_USER/Downloads/SentinelEV-release.tar.gz
cd SentinelEV
bash dashboard.sh
```

## Controls

* The initial page requests the default recording at 80% and pauses at zero.
  Select a scenario, check Initial SOC (0–100), then **Run ECU**. Changing
  the selection alone leaves the previous recording labelled and paused.
  Presets include Low battery at 21%, Sensor failure, Combined faults,
  Safety priority, Thresholds, No path and Malformed CSV.
* Play/pause, restart, drag the timeline or choose 0.5×, 1×, 2× or 5×.
  Click **Events**, a marker or an event chip to seek and pause. The check mark
  identifies the C decision. Colored unselected conditions can be active together.
  The watchdog is an additional inhibit. Distance and TTC dashes mean unavailable.
* **Systems** shows recorded sensor ages, fan, battery, V2V, CAN and OBD events.
  A held sample is still within the freshness window. A stale sample is aged
  three ticks or more. V2V counts activation ticks. Multiple valid datagrams
  during one tick can share a single expiry update.
* **Analytics** has seven charts. Hover for timestamp and values, click to seek.
  CAN counts are cumulative. Future samples are dimmed. State durations and
  mean speed use intervals 1–70. The initial observation consumes no interval.
* **Missions** reports full-run statistics and checks specific observations.
  **Run reference checks** executes default, 21% low battery and sensor failure.
  The summary still names the selected recording. PASS applies only to the
  printed objective. NOT VERIFIED includes missing evidence. Terminal ANSI
  needs separate terminal tests. No score or certification is inferred.
* **Present** (P) hides setup and tabs. **Fullscreen** (F) toggles browser
  fullscreen. Space toggles playback and arrows step when focus is outside
  form fields. See [the demonstration sequence](MONDAY.md).

## Editor

Choose **Editor** to copy the selected file. Load one of eight examples to
replace the draft and its starting charge. Select **Edit**, change the labelled
values and select **Save event**. Delete removes one row. **Reset editor**
restores the file and SOC from when the editor opened. Select **Guide** in the
player to seek by mission. Missing observations are labelled explicitly. **New CSV** starts a header.
Use the event selector, tick and space-separated arguments, or edit the preview.
Add event inserts after existing events at the same tick. Download saves the
preview, including any unsaved edits. Check the SOC field inside the editor before running.
Run the custom CSV to validate through the real C parser and begin playback.
The last successful custom input remains in the tab until reload.

```csv
tick,event,args
0,DRIVER,53 1
8,UDP,BRAKE
```

This example requests 53 km/h with music, then requests V2V braking at 8 s.
The recorded expiry should be 13 s. The editor also supports RANGE, TEMP,
CLOSE, CLEAR, ATTACK and DROP. See [the scenario grammar](../README.md)
for units and arguments. Use ascending or equal integer ticks from 0 through 70.
CSV syntax errors prevent sensor startup. A syntactically valid attack may
instead be rejected by CAN during a successful run. Those rejections are evidence
of filtering. Original files remain unchanged.

## Data path and boundaries

1. `make gui` builds the normal executable and dashboard/server.c. Only the
   optional launcher starts the IPv4 loopback service. Fixed assets and scenario
   names are allowlisted. POST /run requires matching Origin and Host, raw CSV
   (up to 128 KiB) and a finite X-Initial-SOC. The gateway serializes requests,
   uses a private temporary directory per drive, executes a fixed absolute
   executable via execl and reaps it. User input never becomes a shell command.
2. The ECU parent collects the simulated CAN/UDP batch, runs the existing
   control and navigation tasks and exports the completed snapshot. To inspect
   directly, run `SENTINELEV_TELEMETRY=1 bash run.sh`. This writes normal
   project logs and logs/telemetry.jsonl. Without that flag the CLI leaves
   the telemetry file alone. The browser service uses its own private logs.
3. Each JSON line contains tick, state, decision, speeds, PWM, SOC and cumulative
   energy changes in SOC points, warnings, sample values and freshness,
   fusion/TTC, fan, V2V expiry, DTCs, CAN counters, grid, route and GPS.
   Null represents an unavailable reading. The HTTP response appends the event
   log and plain stdout using --EVENTS--, --OUTPUT-- and --END-- lines.
   OBD answers come directly from stdout. recording.js checks 71 ordered
   snapshots and decision records and builds events. views.js renders SVG,
   Canvas and HTML. app.js handles playback, selection and editing.
4. Only use on a trusted local machine. There is no authentication against
   other local processes. Never expose the service through a proxy or port
   forwarding to other machines. Closing a tab does not cancel a running drive.
   Interrupted servers can leave private temporary data under /tmp/sentinelev-ui-*.

## Troubleshooting and verification

* Port occupied? Use `PORT=8790 bash dashboard.sh` and open http://127.0.0.1:8790/.
  If Windows cannot connect, check the terminal, try localhost on the same port,
  and check WSL localhost forwarding. Avoid binding to a public interface.
* Build failure? Confirm gcc and make are installed, then run `make -B gui`.
  For missing or incomplete data, check free space in /tmp and loopback access.
  Restart and retry. On failure an existing recording stays clearly labelled.
* HTTP 422 indicates the C run failed. Check tick ordering, argument count,
  numeric ranges, supported names and the terminal error shown in the page.
  The parser can return a generic invalid argument without a row number.
  Very large UDP bursts may exhaust the host queue and trigger the ECU timeout.
  The UI has a 15-second request timeout. Use short demonstration scenarios.
* The speed arc tops out at 120 km/h. Numeric speed reflects the recording.
  Grid movement follows recorded positions only. The default drive ends short
  of the destination. The original model has no separate stop at 0% SOC.
* Run `make -B test` and `bash tests/verify.sh` (requires Valgrind).
  Run `make test-dashboard` and `bash run.sh --live` in a real terminal for ANSI.
  Optional browser automation requires Node, playwright-core and a compatible
  Chromium executable on the testing machine only. Start the server, then run
  `CHROMIUM_PATH=/usr/bin/chromium node dashboard/browser-test.cjs` with
  playwright-core resolvable via NODE_PATH or an installed test environment.
  Set PORT in both terminals if changed. The test deliberately triggers a
  malformed CSV response and a network failure. Neither should crash the page.

## Original GUI verification record on the development host

See [final polish verification](../docs/presentation/VERIFICATION.md) for the expanded tests and stress results.

* Baseline and final GCC C11 builds passed without warnings. Integrated smoke,
  16 integration groups and six unit suites passed in normal and instrumented
  builds. The verification script reported nine successful Memcheck runs.
* Opt-in default telemetry produced 71 samples. Plain output, events and GPS
  matched baseline. Separate telemetry runs under ASan/UBSan with leak detection
  and Valgrind matched plain output. Both Valgrind processes reported zero
  errors, no leaks and only standard descriptors. The pseudo-terminal live
  run also preserved the plain log. The server ran under ASan/UBSan during
  browser tests. It was stopped by signal, so no server exit leak result is claimed.
* Headless Chromium passed cockpit comparisons for all 71 ticks, both chart
  tooltips at 35 s, timeline seeking, playback, presentation, fullscreen,
  reference checks, all presets, editor download and the 53 km/h example
  including a repeat at 52% SOC. At 390, 1024 and 1440 pixels there was no
  horizontal document overflow. The 1366 × 768 cockpit was inspected visually.
  Expected console failures were HTTP 422 for malformed CSV and a deliberately
  aborted request. Truncated telemetry was rejected. No uncaught page errors.
* The first browser test assumed synchronous fullscreen and attempted to parse
  an intentionally truncated fixture. The corrected test waits for fullscreen
  and checks the displayed error for that fixture. An occupied port failed
  with alternate-port guidance. A request for Makefile returned 404 and invalid
  SOC or duplicate request headers returned 400.
* The Windows browser/WSL pairing, projector and second physical laptop
  still require an on-site rehearsal.
