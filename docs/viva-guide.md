# SentinelEV | Learn the whole system

Both students should trace a complete tick, operate the demo and explain a
failure in the other student's subsystem. Start with the [demo](demo.md),
then switch roles. The [test results](test-results.md) distinguish measured
outcomes from the predictions at the end of this guide.

## A 35-minute code reading session

### Minutes 0–4 · Identify what changes

Read include/vehicle.h from Sample to Vehicle. A sample has a number, a
validity bit and the tick when it arrived. A zero reading at tick 0 can be
real. Compare requested_kmh, target_kmh, actual_kmh and sensors.speed_kmh.
At 35 the driver still wants 90, the target is 20 and the vehicle is at 45
after applying this interval's command. Feedback came from the preceding
actual speed. A command and a measurement describe different moments.

Read src/main.c. Trace --soc and --scenario to drive_run. The default CLI
selects scenarios/default.csv. A NULL path passed directly to platform_start
has different semantics and supplies only background sensor heartbeats.

### Minutes 4–9 · Follow the child

Start at platform_start in src/platform.c. In src/scenario.c, parse reads a line,
number validates exact fixed point, event handles its arguments and finish
adds the held samples to the batch. A 40 km/h request becomes 4000 or 0x0FA0.
The process creates connected sockets and two pipes before fork. Return value
zero enters sensor_loop. The positive PID belongs to the parent.

Draw arrows for the six-byte request, UDP packets and the eight-byte response
header followed by CAN records. The parent closes the child ends and frees its
scenario copy. The child sends UDP before the header. It substitutes the request's
speed bytes into speed records. Look at ipc.c to see why read and write advance
by the number of bytes actually transferred.

### Minutes 9–14 · Trace one accepted and one rejected record

In src/can.c trace can_encode and can_decode. For the first command, the ID is
01 00, length 03 and payload 0F A0 01. The five unused bytes are zero. XOR is AC.
Follow platform_dispatch to driver. Then try length 1 for CAN_SPEED. The rule
requires 2, so only bad_length changes. src/events.c records that outcome.

Open src/v2v.c. Follow receive_one for a six-byte message that starts with
BRAKE. The five-byte destination buffer is full but MSG_TRUNC reveals an extra
byte. The message still counts toward completion. In receive_batch see how
the pending action stays local until count and transport checks pass.

### Minutes 14–21 · Follow the control table

In src/drive.c read the controls array, then src/scheduler.c. All five
callbacks are due at every tick including zero. In src/control.c follow
control_watchdog, control_thermal, control_fusion, control_arbitrate and
control_step in order. Put a finger on each warning bit as it changes.

At tick 1 the target is 40, the measured speed is zero and the derivative is
zero on the first PID sample. Feed-forward contributes 33.33, proportional
action contributes 48 and integral action contributes 4. Duty is about 85.33%.
Acceleration is clipped to 12 km/h. The powered interval costs about 0.5556
charge points. Compare `grep '^1 DECISION' logs/events.log` after the baseline.

At tick 20 the closing speed is 10 m/s. Calculate 0.8 x 18 + 0.2 x 19 and
divide by 10. Watch the state change to BRAKE. At tick 55 find the DTC
allocation and at 65 locate the pointer update and free. Check that a stale
battery reading never authorizes a clear.

### Minutes 21–26 · Trace the route

In src/navigation.c find map, best_open, route_plan and route_step. Mark the
old route across row 0 and down column 7. Change (4,7) to blocked, start from
(0,4) and follow the replacement path. A good path does not imply movement.
At tick 25 actual speed is zero. In src/gps.h a row adds 5 ten-thousandths
to latitude and a column adds 5 to longitude. Confirm the last GPS record.

### Minutes 26–31 · Explain the outputs

Read src/dashboard.c for the warning mask, DTC list and the explanation
selected from the actual state. Inspect observe in src/drive.c for charge deltas
and state changes. Read the 60-second OBD block. Contrast the display's
five-second spacing with the one-second decision events. Follow run.sh to see
how stdout stays plain in the live mode. The one-second presentation pause
occurs outside the transaction and does not drive the simulation.

### Minutes 31–35 · Force a failure and teach it back

Use scenarios/malformed.csv to exercise startup rejection. Use no-path.csv
to see a handled problem that permits the rest of the drive. Read the last
group of tests/integration.sh to see how /dev/full tests output failure.
Vaishnavi explains PID saturation and the thermal clear. Vanya explains the
pipe barrier, validation order and A* tie. Exchange roles for a second pass.

## 48 viva questions and answers

### Execution and communication

1. **Where does the simulation begin?** main validates CLI settings, chooses the scenario and calls the shared drive. The parent constructs a fresh Vehicle.
2. **Why are there 71 observations?** Both endpoints 0 and 70 are included. Tick 0 has no elapsed interval.
3. **Why fork?** The child models an independent input producer. The parent alone owns vehicle changes.
4. **Why two pipes?** The request flows from parent to child. Responses travel in the other direction with one writer per pipe.
5. **Why close unused ends?** A stray writer can keep a reader waiting for EOF after the intended writer has exited.
6. **What does the request contain?** A 32-bit tick and previous actual speed in unsigned hundredths of km/h.
7. **How does the parent know it has a whole tick?** The tick must match and all announced frames and datagrams must be consumed. A rejected item counts.
8. **How are partial reads handled?** transfer advances an offset, retries interruptions and keeps the same absolute end time.
9. **Why use a monotonic clock?** Clock corrections should not change the I/O timeout. Vehicle decisions use only the simulation tick.
10. **How does the child end?** Closing the request writer delivers EOF. The parent waits for the child and can force termination after failure or timeout.
11. **Why use waitpid rather than just kill?** A terminated child retains exit information until reaped. waitpid collects it.
12. **How are tasks scheduled?** A task is due at or after first when the tick offset is divisible by period. Ordered table traversal makes ties predictable.

### Validation and security

13. **Why serialize explicitly?** Compiler padding and machine byte order vary. Explicit encoding fixes the 12-byte wire layout.
14. **Where does the payload length matter?** It must match the rule and fit eight slots before any checksum loop reads the payload.
15. **What does XOR include?** Both ID bytes, the length and exactly the declared payload. Padding is checked separately.
16. **What can XOR miss?** Changes that cancel in XOR. It provides no sender authentication.
17. **Which rejection wins for a bad ID and bad checksum?** Unknown ID wins because validation stops at the first failing stage.
18. **Why use function pointers?** Each rule binds one identifier and length to a callback. Only validated records reach the callback.
19. **What consumes a flood slot?** A known ID with correct length and checksum. An invalid payload value still consumes quota.
20. **Why three flood rejections?** The eight speed copies replace that tick's heartbeat. Five pass, three exceed the quota.
21. **Why keep a valid refresh at 17?** The XOR test must not accidentally deprive the speed sensor of its scheduled good reading.
22. **Why connect UDP sockets?** The kernel restricts incoming packets to the paired loopback endpoint. This is local filtering.
23. **How can a long packet impersonate BRAKE?** A short buffer could contain only its first five bytes. MSG_TRUNC prevents accepting the prefix.
24. **Why can a batch of 256 still fail?** The count fits the protocol but the operating-system receive queue has a separate byte limit. Missing messages cause timeout.

### Control and diagnostics

25. **What is driver intent?** requested_kmh persists until a new driver command. Temporary limits change target_kmh.
26. **What is PWM?** A duty percentage representing the fraction of a switching period energized. The model maps duty to speed response.
27. **What is feed-forward?** The base duty is 100 times target divided by 120. PID adds measured-error correction.
28. **What do P, I and D do?** P uses current error, I accumulates error and D responds to its change. The first derivative is zero.
29. **How is integral windup reduced?** The candidate sum is not stored when the current error would drive duty farther beyond a limit.
30. **Why can actual speed exceed a cap?** The target changes immediately. The plant has bounded acceleration and deceleration.
31. **How is charge consumed?** Current times equivalent duration divided by pack charge capacity gives the fraction used. A powered interval consumes 5/9 percentage point.
32. **What happens at exactly 20%?** The low-charge condition uses strictly below 20. A crossing during integration affects the next arbitration.
33. **What happens at zero SOC?** The model clamps charge to zero but retains the low-charge cap. It lacks a separate depleted-pack stop rule.
34. **Why weight LiDAR more?** Its variance 0.04 is one quarter of 0.16. Normalized inverse variances produce 0.8 and 0.2.
35. **What is TTC?** Fused distance divided by positive closing speed. It estimates remaining time if relative speed stays constant.
36. **Does TTC equal to two trigger BRAKE?** No. The condition is strictly less than two seconds.
37. **When does the model regenerate?** BRAKE returns 0.02 SOC points per km/h actually lost. Thermal stops do not earn regeneration.
38. **How is music restored?** The mute flag changes independently of music_requested. The original request survives braking.
39. **What is hysteresis?** Different switching thresholds retain the previous fan state in the intermediate band, reducing chatter.
40. **Why store a DTC after cooling?** A latched fault requires an explicit clear with fresh, acceptable temperature data. Cooling alone is insufficient.
41. **How is a duplicate P0A7E avoided?** Thermal control searches the linked list before allocating. Clear unlinks and frees the matching node.
42. **How do conflicting warnings behave?** All active bits remain visible. The watchdog can inhibit motion. Otherwise battery, obstacle, V2V, low charge and driver demand determine the outcome in that order.

### Route and verification

43. **Why is Manhattan distance admissible?** Each legal step changes one coordinate by one. Ignoring walls cannot overestimate the minimum required moves.
44. **How are ties broken?** Lowest g plus h wins. Equal scores use FIFO insertion order with right, down, left and up expansion.
45. **What happens on no path?** The planner returns 1, clears dirty and leaves no usable path. Movement holds until a map change prompts another search.
46. **Why can a GPS position repeat?** Every fifth tick is recorded even when actual speed is zero. The baseline holds at 25, 55 and 60.
47. **How was deterministic output checked?** Repeated executions compared the full transcript, ordered event log and GPS bytes. The live view produced the same plain files.
48. **What did memory testing establish?** Checked runs had no sanitizer findings or reported Memcheck errors. These observations do not prove all possible executions safe.

## 24 surprise-round exercises

Use a scratch file for new inputs. Run `mkdir -p build`, then
`printf '%s\n' '0,DRIVER,40 1' '5,RANGE,1 20 20 10' >build/surprise.csv`.
Run `./run.sh --scenario build/surprise.csv` and inspect
`grep '^5 ' logs/events.log`. For each row below start with the indicated
settings and a fresh run. Unless stated otherwise use an initial driver
command of 40 with music on and SOC 80. These are predictions to explain
before running, including cases that go beyond the automated tests.

| # | Changed input | Expected behavior |
|---|---|---|
| 1 | Replace driver line with 0,DRIVER,0 0 | STOPPED, target zero and music off |
| 2 | Replace with 0,DRIVER,90 1 | First powered duty saturates high |
| 3 | Start with --soc 20 | No low flag at 0, then a powered interval crosses below 20 |
| 4 | Start with --soc 19 | Target 30 immediately |
| 5 | Start with --soc 19 and request 12 | Cap does not raise the request above 12 |
| 6 | 5,RANGE,1 20 20 10 | TTC 2.0000, no obstacle brake |
| 7 | 5,RANGE,1 19.99 19.99 10 | TTC 1.9990, BRAKE and mute |
| 8 | 5,RANGE,1 18 19 0 | Nonclosing, TTC unavailable |
| 9 | 5,RANGE,1 18 19 -2 | Receding, no TTC brake |
| 10 | 5,RANGE,0 0 0 0 | Fresh absence is not a stale sensor |
| 11 | 5,UDP,BRAKE | Cap through 9, expiry at 10 |
| 12 | Add 8,UDP,BRAKE after case 11 | Renew through 12, expiry at 13 |
| 13 | 5,UDP,BRAKEX | Extra byte rejected, no cap |
| 14 | 5,TEMP,90 60 | Fan on, no new battery fault |
| 15 | 6,TEMP,85 60 after case 14 | Fan stays on inside hysteresis band |
| 16 | 7,TEMP,80 60 after case 15 | Fan off at equality |
| 17 | 5,TEMP,25 60.1 | P0A7E, immediate STOPPED |
| 18 | Add 6,TEMP,25 40 after case 17 | Still latched until a clear request |
| 19 | Add 7,CLEAR,1 after case 18 | Fault clears and driver intent resumes |
| 20 | DROP,RANGE at ticks 5, 6 and 7 | Age three at 7 inhibits motion, refresh at 8 restores it |
| 21 | 5,CLOSE,7 7 | Goal blocked, no route, GPS holds |
| 22 | 5,ATTACK,FLOOD | Eight speeds, three flood rejections |
| 23 | 5,ATTACK,XOR | One bad checksum and a separate fresh speed sample |
| 24 | 5,CLOSE,8 0 | CSV fails before fork because row 8 is outside the map |

End by swapping speakers. One student chooses three input changes and the
other predicts the winning state, the warning mask and whether a GPS move
is possible. Compare the prediction with the event stream before changing code.
