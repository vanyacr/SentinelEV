# SentinelEV · Viva and surprise round

Answer first in one sentence. Then show the field, event or function that supports your answer. Both students should practise both halves.

## 40 questions with answers

### System and timing

1. **What is the vehicle ECU here?** The parent C program reads simulated inputs, selects a safe response under the project rules and updates a model of vehicle motion.
2. **What is real in this demonstration?** Linux processes, pipes, UDP sockets, the control calculations and files are real. Sensors, motor, battery and roads are models.
3. **Why separate parent and child?** The child supplies inputs like a sensor device. One parent owns the authoritative vehicle state, so two writers cannot race to update it.
4. **What passes through each pipe?** The request contains a tick and previous speed. The response contains a matching tick, two counts and the CAN records. UDP messages travel separately.
5. **How does the parent know a tick is complete?** It consumes every announced record and datagram including rejections. A missing item leads to an error by the deadline.
6. **What if read returns only part of a frame?** The IPC code advances the buffer pointer and reads the remaining bytes under the original monotonic deadline.
7. **Why 71 observations in 70 seconds?** Tick zero shows the starting decision. Only ticks 1 to 70 integrate elapsed motion.
8. **Does a slow laptop change the physics?** Decisions use simulation ticks. Display pacing is independent. A real I/O timeout aborts a drive.
9. **How are periodic tasks ordered?** The scheduler checks the first tick and period and calls eligible tasks in array order. A zero period is invalid.
10. **What prevents a zombie process?** Shutdown closes owned descriptors and reaps the sensor child with waitpid, handling interruptions.

### Motion and safety

11. **What are the three speed values?** Requested is driver intent. Target is the selected command. Actual is the simulated response.
12. **Why does tick zero show CRUISE at zero speed?** The controller accepted the request but no driving interval has passed.
13. **What does PID do?** It corrects measured speed error using the current error, accumulated error and change in error. This model adds a target-based starting duty.
14. **Why clamp PWM?** The motor command represents a switching duty percentage. Its allowed range is 0–100.
15. **Why prevent integral windup?** Accumulating more error while already pushing into saturation can delay recovery. The code freezes that update.
16. **When is overspeed flagged?** Actual speed must exceed 80 km/h. Requesting 90 alone does not trigger it.
17. **How is SOC calculated?** One powered, moving interval costs about 0.5556 percentage points from the assumed 100 A draw, ten equivalent seconds and 50 Ah capacity.
18. **Does low charge always command 30?** Below 20% the cap is 30. A smaller request stays smaller. The flag may update one tick before arbitration uses it.
19. **Why is LiDAR weighted more?** The assumed variance is 0.04 versus 0.16 square metres. Inverse variances yield weights 0.8 and 0.2.
20. **Why does 18.2 m trigger braking?** At 10 m/s closing speed TTC is 1.82 seconds, below two. Distance alone cannot decide this.
21. **What happens when closing speed is zero?** TTC is unavailable. The controller avoids division by zero and does not trigger a TTC brake.
22. **Why is the vehicle still moving while braking?** BRAKE removes at most 25 km/h per interval. At tick 20 actual falls to 68.49 while target becomes zero.
23. **What is recovered during braking?** The model adds 0.02 SOC points per km/h lost under BRAKE. A fault stop does not receive that credit.
24. **How are conflicting hazards resolved?** Battery fault or stale required data inhibits motion. Otherwise obstacle wins, then a zero request stops, then V2V outranks low charge and ordinary demand.
25. **Why two fan thresholds?** On at 90°C or above and off at 80°C or below avoids repeated toggling near one threshold.
26. **Why does cooling alone fail to restart the vehicle?** The battery fault is latched. A fresh safe battery reading and a clear request are both required.
27. **What is P0A7E?** The project stores it as the battery overtemperature trouble code. At 60 seconds the simulated OBD queries expose it.
28. **What is the difference between no obstacle and no sensor?** An explicit absence is a valid update. Missing refreshes age the last sample and trigger the watchdog at age three.

### Communication, navigation and evidence

29. **Is this a real CAN bus?** It is a CAN-style 12-byte record carried in a pipe. The project uses no physical CAN controller.
30. **What is the validation order?** ID, length, checksum, per-ID frequency, then payload values. Only accepted records reach handlers.
31. **Why three flood rejections?** Eight eligible speed records replace the tick's normal speed heartbeat. Five fit the limit and three exceed it.
32. **Can XOR authenticate a sender?** No. It detects some corruption. The exercise also uses allowlisted IDs, rate checks and value validation.
33. **How does V2V differ from obstacle braking?** Exact loopback BRAKE limits target to 20 for five ticks. A local obstacle hazard commands BRAKE with target zero.
34. **Why does a message at 35 expire at 40?** The code tests tick less than expiry. Ticks 35–39 are five active observations.
35. **How does A* choose a cell?** Lowest steps so far plus Manhattan distance. Equal scores use insertion order. Expansion order is right, down, left, up.
36. **How was shortest distance checked?** Navigation tests compare A* with independent breadth-first search on the unit-cost grid.
37. **Why did the default drive end at (2,1)?** There are only 14 scheduled movement opportunities, and stops and a detour reduce progress. Eleven moves occurred.
38. **Where do GPS coordinates come from?** The simulated grid adds 0.0005 degrees per row to latitude and per column to longitude. There is no GPS receiver.
39. **How do you prove the browser uses C data?** Change an input, run the executable again and compare the new recording to logs. Browser tests compare speed, charge and position at all 71 ticks.
40. **What would you improve before any real-world use?** A real vehicle would need a different validated safety process, physical models, authenticated communication and hardware tests. This project is educational.

## 15 practical challenges

Run each block independently in Bash from the repository root. Each creates a private temporary CSV, runs the original executable through the wrapper and displays selected event lines. Review logs before the next run replaces them. The first line in the CSV is the header. The SOC option is a command-line input. To use the browser, copy only the CSV lines into Editor, set the same initial SOC and select Run ECU.

### 1. Start near the charge threshold

**Predict first.** At tick 2 the charge drops below 20%. Tick 3 selects SLOW with a 30 km/h target. Arbitration runs before energy integration.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,50 1
CSV
bash run.sh --soc 21 --scenario "$input"
grep -E '^(3) ' logs/events.log
```

### 2. Emergency braking

**Predict first.** At 9 the fused 18.2 m gives 1.82 s. BRAKE mutes music and recovers charge. At 15 absence releases it.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,50 1
9,RANGE,1 18 19 10
15,RANGE,0 0 0 0
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(9|15) ' logs/events.log
```

### 3. Exactly two seconds

**Predict first.** The object is present but 20 / 10 equals 2. The comparison is strict so CRUISE continues.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,50 1
9,RANGE,1 20 20 10
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(9) ' logs/events.log
```

### 4. Non-closing object

**Predict first.** At 6 the distance is 4 m. Zero closing speed makes TTC unavailable. No collision brake is commanded.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
6,RANGE,1 4 4 0
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(6) ' logs/events.log
```

### 5. Overheat and cool without clearing

**Predict first.** P0A7E latches at 8. At 12 the fan turns off but STOPPED persists because cooling alone cannot remove the fault.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
8,TEMP,95 65
12,TEMP,78 40
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(8|12) ' logs/events.log
```

### 6. Deny then accept clearance

**Predict first.** The clear at 6 fails while hot. Exactly 60°C is safe for a fresh explicit clear at 9. The original request resumes.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
5,TEMP,90 61
6,CLEAR,1
9,TEMP,80 60
9,CLEAR,1
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(6|9) ' logs/events.log
```

### 7. Fan memory

**Predict first.** Fan on at 3, still on at 4 and off at 6. The gap prevents rapid toggling.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
3,TEMP,90 25
4,TEMP,85 25
6,TEMP,80 25
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(4|6) ' logs/events.log
```

### 8. CAN validation

**Predict first.** Six rejections across three ticks. Unknown and length fail first, then three excess frames and one bad checksum. Valid speed refresh prevents a stale stop.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
3,ATTACK,UNKNOWN
3,ATTACK,LENGTH
4,ATTACK,FLOOD
5,ATTACK,XOR
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(3|4|5) ' logs/events.log
```

### 9. Renew V2V

**Predict first.** The first cap would expire at 13. The second moves expiry to 16. Target is 20 at 15 and 60 at 16.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,60 1
8,UDP,BRAKE
11,UDP,BRAKE
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(15|16) ' logs/events.log
```

### 10. Incorrect radio text

**Predict first.** The lowercase packet is consumed but does not match the five uppercase bytes. Tick 8 retains a 60 km/h target.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,60 1
8,UDP,brake
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(8) ' logs/events.log
```

### 11. Change the route early

**Predict first.** At 12, two moves have occurred. A* plans from (0,2) and avoids (4,7). The next move is due at 15.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
12,CLOSE,4 7
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(12) ' logs/events.log
```

### 12. Unreachable goal

**Predict first.** The blocked goal produces no path before the first move. GPS stays at (0,0). Navigation has no authority to change motor speed.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
5,CLOSE,7 7
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(5) ' logs/events.log
```

### 13. Watchdog and recovery

**Predict first.** Age reaches three at 12. STOPPED and zero PWM follow. Fresh input allows CRUISE at 13.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
10,DROP,SPEED
11,DROP,SPEED
12,DROP,SPEED
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(12|13) ' logs/events.log
```

### 14. Four hazards at once

**Predict first.** At 9 battery wins over obstacle, V2V and low charge. After clearance the obstacle wins at 10, V2V at 11 and low charge at 14. Watch the reason field.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,60 1
9,RANGE,1 18 19 10
9,UDP,BRAKE
9,TEMP,95 65
10,TEMP,78 40
10,CLEAR,1
11,RANGE,0 0 0 0
CSV
bash run.sh --soc 19 --scenario "$input"
grep -E '^(9|10|11|14) ' logs/events.log
```

### 15. Stale thermal input during clear

**Predict first.** At 8 both stale and battery flags are active. Clearance is denied. At 9 a fresh safe measurement and request allow recovery.

```bash
input=$(mktemp)
cat >"$input" <<'CSV'
tick,event,args
0,DRIVER,40 1
5,TEMP,90 65
6,DROP,TEMP
7,DROP,TEMP
8,DROP,TEMP
8,CLEAR,1
9,TEMP,78 40
9,CLEAR,1
CSV
bash run.sh --soc 80 --scenario "$input"
grep -E '^(8|9) ' logs/events.log
```
