# SentinelEV visual dashboard

Open **index.html** in Chrome or Edge. Keep this directory together. The page works offline without a server or installation. Use the fullscreen icon when presenting.

- **Live Drive** plays the recorded C drive in 70 seconds at 1×. The display starts at tick zero. Select Play to start. Solid chart lines show elapsed samples and dashed lines preview the remaining recording. Regen is cumulative recovery in SOC percentage points.
- **Presentation** opens at the first explanation. Choose Continue to play up to the next checkpoint. At 20 seconds, explain the weighted sensor readings and braking threshold. At 25 seconds, point out the rerouted path. At 60 seconds, read the OBD results. The narrative follows the supplied standard drive.
- **Scenarios** offers the standard drive and six variations. Select a case, then Play or Jump to event. Try Combined faults and open View all to inspect competing warnings and safety priority.

Use the timeline to seek, click a marker or event to pause there, and use the skip button to jump to the next event. Playback pauses when the tab becomes hidden. Returning to a mode starts it at zero.

## Data source

This viewer plays a snapshot. It never issues commands to a running controller. The included telemetry.js was generated with the simulator from commit 6179e63. It includes the input scenarios, decision events, GPS logs, transcripts and paths exported using the original C route_plan function. Temperatures reflect scenario inputs, including the last held temperature during dropped samples. The watchdog indicates stale data. The illustration is generated artwork.

After changing the C source or the scenario files, run the following from the repository root in Ubuntu or WSL, then refresh the browser.

```bash
bash visual/refresh.sh
```

The exporter builds in a temporary directory and runs the seven valid scenarios. It leaves normal drive logs alone. The malformed fixture is a negative test and has no drive. If you change the standard mission sequence, update the presentation notes in model.js as well.

Optional regression check with Node.js installed on Windows or Linux (no packages required)

```bash
node visual/test.cjs
```

The existing terminal simulation and its build do not require Node.js or this directory.
