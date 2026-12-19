# Ten-minute demonstration | SentinelEV

Use Ubuntu or WSL2 in a terminal at least 100 columns wide. Before the demo
run `make -B test` and `./run.sh`. Keep a second terminal open at the project
root. Runs replace logs, so inspect each set before beginning the next.
Do not run two drives simultaneously in one directory.

## 00:00–01:00 · Vaishnavi · What runs where

Draw the parent, child, two one-way pipes and UDP socket pair. Show
`cat scenarios/default.csv`. Point to driver intent, discrete commands and held
range and temperature groups. Explain 71 decisions over 70 elapsed intervals.

## 01:00–02:00 · Vaishnavi · Start and explain the screen

Run `./run.sh --live`. The dashboard refreshes every second for 70 seconds.
Call out initial CRUISE with 40 requested, music on and actual speed still
zero. Show `head -13 logs/output.log`. The live display has color.
The transcript is plain. Hand over to Vanya to explain why speeds differ.

## 02:00–03:20 · Vanya · Feedback and braking

```bash
grep -E '^(1|10|13|19|20|30) (DECISION|FUSION)' logs/events.log
```

Explain the feed-forward duty and PID correction. At 10 the 90 request
saturates duty. At 13 actual speed exceeds 80. Compute 18.2/10 aloud.
At 20 speed falls by 25 and SOC gains 0.50 points. At 30 music resumes.

## 03:20–04:30 · Vaishnavi · Security and IPC

```bash
grep ' REJECT ' logs/events.log
tail -1 logs/output.log
```

Count six rejected records and explain why eight speed records create three
flood rejections. Show the valid refresh at 17 in the scenario implementation.
Mention the count barrier and the timeout on maximum-size UDP bursts.

## 04:30–05:40 · Vaishnavi · Navigation and V2V

```bash
grep -E ' PLAN | CLOSE | V2V |^(35|39|40) DECISION' logs/events.log
cat logs/gps.csv
```

Trace (0,4) through the closure, then the stationary row. The new path has
18 moves. At 35 target is 20 and actual is 45. Explain the exclusive expiry.
The car finishes at (2,1), short of the goal.

## 05:40–06:50 · Vanya · Thermal latch and diagnostics

```bash
grep -E ' FAN | DTC | CLEAR ' logs/events.log
grep -A4 '^OBD at' logs/output.log
```

Explain hysteresis and why cooler battery data alone cannot clear a stored
fault. Read the four tick-60 answers, then identify the tick-65 release.

## 06:50–08:00 · Vanya · Low charge and priority

```bash
./run.sh --soc 21 >/dev/null
grep -E '^(2|3|35|40) DECISION' logs/events.log
./run.sh --scenario scenarios/priority.csv --soc 19 >/dev/null
grep -E '^(0|1|2|5) DECISION' logs/events.log
```

Predict each winner before reading the line. SOC below 20 first affects
arbitration on the next tick. Disclose that zero indicated SOC remains capped
in the educational model.

## 08:00–09:00 · Both · Surprise input

Vaishnavi runs the sensor failure and explains why DROP preserves timestamps.
Vanya predicts the inhibit and recovery before the log is shown.

```bash
./run.sh --scenario scenarios/sensor-failure.csv >/dev/null
grep -E '^(9|10|11|12|13) DECISION' logs/events.log
```

## 09:00–10:00 · Both · Evidence and limitations

Run `make test-integration` then `./run.sh | tail -6` to restore the baseline.
Vaishnavi names the route and UDP limitations. Vanya explains why this plant,
energy scale and priority rules require validation before hardware use.
End with the two students exchanging one question from the viva guide.
