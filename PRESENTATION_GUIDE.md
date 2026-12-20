# SentinelEV · Monday presentation

## Before the audience arrives

Open two Ubuntu terminals in the project directory. In the first, run `bash dashboard.sh`. Open http://127.0.0.1:8787/ in the browser. If the port is occupied, use `PORT=8790 bash dashboard.sh` and open http://127.0.0.1:8790/. Keep this terminal running.

Leave Default drive at 80% paused on tick zero. Check the projector, select Present and use fullscreen. In the second terminal have `bash run.sh --live` ready. The terminal bonus needs an interactive terminal. For the custom demonstration, agree who operates the mouse. One person should speak while the other navigates.

## Ten-minute script

### 0:00–0:50 · Vaishnavi · The question

**Show** the cockpit at zero. Point to requested, target and actual speed.

“Good morning. We're Vaishnavi Mudhole and Vanya. Our project is SentinelEV, an electric vehicle controller simulation for the Wipro Automotive SmartEV Challenge. Suppose a driver wants to travel at 90 kilometres per hour and a vehicle ahead suddenly gets too close. Which command should the motor follow? We'll show the answer, the inputs behind it and the records that let us check it afterwards.”

### 0:50–1:45 · Vaishnavi · Architecture and mission 1

**Show** Guide → M1. Play for a few seconds and pause.

“The driver starts by asking for 40 with music on. At zero seconds no time has elapsed, so actual speed starts at zero. A Linux child process simulates sensors. The parent sends the current tick and previous speed down a pipe. The child replies with CAN-style records through another pipe. Nearby vehicle warnings use a real local UDP socket. Only the parent changes vehicle state.”

“The C controller has already completed this drive. The browser is playing back the recorded results. Pausing here gives us time to inspect a decision.”

### 1:45–2:45 · Vanya · Mission 2

**Show** Guide → M2 at 10, then the overspeed event. Exit Present to open Analytics. Hover over speed and PWM.

“At ten seconds the driver requests 90. The PID controller uses the error now, its history and how fast it changes. PWM is our motor duty command, limited to 100 percent. The motor takes time to respond. The warning appears only when actual speed goes above 80.”

“Charge decreases according to current and equivalent time. We accelerate consumption to make the change visible. In a separate 21 percent run we verified that dropping below 20 limits the target to 30.”

### 2:45–3:30 · Vaishnavi · Mission 7 in timeline order

**Show** Guide → M7 at 16. Open Systems. Step to 17.

“Here we inject an unknown identifier, a wrong length, too many speed frames and a damaged checksum. Eight speed frames arrive in one tick. Only the first five are eligible to pass the rate check. The three extra frames explain half the six rejections. The parent counts rejected messages without applying their payloads. XOR checks corruption, but it cannot authenticate a sender.”

### 3:30–4:25 · Vanya · Mission 3

**Show** Guide → M3 → Emergency braking at 20. Point to TTC, mute and the three speeds.

“LiDAR reports 18 metres and the camera 19. We give LiDAR four times the weight because its assumed uncertainty is smaller. That gives 18.2 metres. At a closing speed of ten metres per second we have 1.82 seconds to collision. That's below two, so the controller commands braking and mutes the music.”

“The driver still requests 90. Target is now zero. Actual speed is still about 68.5 because braking takes time. The model recovers half a charge point in this interval.”

### 4:25–5:10 · Vaishnavi · Mission 4

**Show** the map at 24 and 25 using the slider or arrows. Trace the crossed cell and new route.

“The road at row four, column seven closes. A* starts again at our actual cell, zero comma four. It ranks cells by steps already taken plus the remaining row and column differences. We only move every five seconds if actual speed is positive. Our GPS coordinates come from this grid. The route changes even while the vehicle is stationary.”

### 5:10–5:50 · Vaishnavi · Mission 5

**Show** Guide → M5. Compare 35 and 40.

“The local UDP message contains exactly five bytes spelling BRAKE. In this project a radio warning limits the target to 20. The local collision response is stronger. At tick 40 the warning expires because the active interval excludes its endpoint. A new valid message could extend it.”

### 5:50–6:55 · Vanya · Mission 6

**Show** Systems. Use Events or the slider for 45, 50, 55, 60 and 65.

“The fan comes on with coolant at 95 degrees and turns off at 78. Separate thresholds prevent rapid switching. At 55 seconds the battery reaches 65 degrees. That exceeds the battery limit and forces a stop. We store the code P0A7E.”

“At 60 the diagnostic query still shows the code. Clearing while hot is denied. At 65 the battery is at 40 degrees and we have another explicit clear request. Now the car can resume.”

### 6:55–7:55 · Both · Three official bonuses

**Vaishnavi** starts `bash run.sh --live` in the second terminal. Return to the browser after showing the changing display.

“We can replay a different CSV without recompiling the controller. That's the scenario bonus. Here is the second bonus, the actual live terminal display. It preserves a plain log for testing. Our browser cockpit is an additional way to inspect the same simulation.”

**Vanya** selects Sensor failure → Run ECU → Events → Watchdog active. Step from 12 to 13.

“The third bonus checks sensor age. The last speed update was at nine. Three seconds without a refresh cause a stop. When fresh inputs return at 13 the controller resumes. A sensor explicitly reporting no obstacle is a valid reading.”

### 7:55–9:00 · Both · Evaluator experiment

**Vaishnavi** selects Editor → Emergency braking. Edit the RANGE row at 9. Set both distances to 20 m, leave presence 1 and closing speed 10 m/s, then Save event → Run ECU. Seek to 9.

“Please predict what happens at exactly two seconds. We can change the input and run the real controller while you watch.”

**Vanya** explains the boundary. Repeat with both distances set to 19 m or ask for another nearby value.

“The comparison is strictly below two. Twenty metres gives exactly two seconds, so there is no emergency braking. Nineteen gives 1.9 seconds, so braking begins. We changed the sensor inputs and left the controller untouched.”

### 9:00–10:00 · Both · Testing, limits and conclusion

**Return to Default drive, 80% → Run ECU → Missions.** Select Run reference checks. The full-run summary is available without waiting for playback to finish.

**Vaishnavi:** “The default run accepted 222 frames and rejected six. It finished at cell two comma one after eleven moves. Stops and the detour left too little time to reach the goal. Large UDP stress bursts can time out. We report that limitation.”

**Vanya:** “Peak speed was 93.69 and final charge was 55.76 percent. Six unit suites and 16 integration groups passed, along with sanitizer and Valgrind checks. The browser can't verify the ANSI terminal by itself, which is why we demonstrated that separately.”

**Together:** “SentinelEV connects simulated sensors, real Linux communication, safety decisions and repeatable evidence. This is a teaching model. Thank you. We'd be happy to try another input.”

## Five-minute backup

If the browser fails, use the original terminal. Run the default first and inspect its logs before changing scenarios. Each new terminal run replaces them.

| Time | Speaker and action | Say |
|---|---|---|
| 0:00–0:45 | Vaishnavi runs `bash run.sh --live`. | “The child simulates sensors and the parent makes decisions. These are the scheduled observations and the live text bonus. The browser normally lets us pause the recording.” |
| 0:45–1:40 | Vanya shows 10 and 20 in logs/output.log. | “The request rises to 90. PID sets duty. Fusion gives 18.2 metres and 1.82 seconds, so we brake, mute and recover charge.” |
| 1:40–2:30 | Vaishnavi runs the event filter below and shows GPS. | “Six injected frames were rejected. We replan from the current cell at 25. The UDP cap applies from 35 through 39. We end at (2,1).” |
| 2:30–3:10 | Vanya points to DTC and CLEAR lines. | “Cooling uses separate fan thresholds. Battery overheating forces shutdown. A hot clear fails and the later safe one succeeds.” |
| 3:10–4:20 | Both run the watchdog and boundary examples below. | “The CSV drives the same executable. At age three the watchdog inhibits motion. Compare exactly two seconds with a value below it.” |
| 4:20–5:00 | Both conclude. | “The ordinary mission and memory checks passed. Large UDP bursts are a limitation. We report the actual end position and show how each decision was made.” |

```bash
bash run.sh --live
cat logs/output.log
grep -E 'REJECT|CLOSE|PLAN|V2V|DTC|CLEAR' logs/events.log
tail -3 logs/gps.csv
bash run.sh --scenario scenarios/sensor-failure.csv
grep -E '^(12|13) DECISION' logs/events.log
bash run.sh --scenario scenarios/thresholds.csv --soc 20
grep -E '^(0|1) (FUSION|DECISION)' logs/events.log
```

---

## One-page revision sheet

**Launch** `bash dashboard.sh` → 127.0.0.1:8787 · P Present · F fullscreen · Guide jumps to evidence · arrows step · Events lists timestamps · Run ECU executes again · `bash run.sh --live` is the backup.

**Flow** CSV → child → pipes and UDP → parent validates → watchdog → heat → fusion → arbitration → motion and battery → navigation → observations. One parent writer. Tick zero starts the clock. 71 samples, 70 intervals and 15 GPS rows.

| Tick | Say this |
|---|---|
| 0 | 40 requested, music on, CRUISE, actual zero |
| 10–13 | Request 90, PWM up to 100%, actual above 80 triggers warning |
| 15–17 | Unknown 1, length 1, flood 3, XOR 1 |
| 20 | (4 × 18 + 19) / 5 = 18.2 m. Divide by 10 = 1.82 s. Brake and mute |
| 25–30 | Close (4,7), replan from (0,4), obstacle clears at 30 |
| 35–39 | UDP BRAKE caps target at 20. Expires at 40 |
| 45–50 | Fan on at ≥90°C, off at ≤80°C |
| 55–65 | Battery >60°C latches P0A7E. Denied at 60. Safe explicit clear at 65 |
| 70 | Actual 72, peak 93.69, mean 43.86 km/h. SOC 55.76%. End (2,1) |

**Priority** Battery or watchdog inhibits motion. Obstacle brakes. Zero request stops. V2V cap 20 precedes SOC below 20% cap 30, then driver. Caps never raise a request.

**Numbers** Powered moving tick costs about 0.5556 SOC points. BRAKE recovers 0.02 points per km/h lost. No TTC for zero or negative closing. Exactly 2 s does not trigger braking.

**Evidence** 222 accepted, six rejected. Six unit suites, 16 integration groups, nine Memcheck checks. Large UDP bursts can time out. No forced arrival or separate zero-charge stop.

**Remember** Vaishnavi explains messages and navigation. Vanya explains control and safety. Both explain testing. Official bonuses are CSV, ANSI terminal and watchdog. The GUI replays actual C data.
