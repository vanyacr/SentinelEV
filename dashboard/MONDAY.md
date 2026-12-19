# Monday demonstration · five minutes

Before class, run `bash dashboard.sh`, open http://127.0.0.1:8787/,
and check the projector in fullscreen. Keep another terminal in the project
directory. Leave the default drive paused at zero.

| Time | Presenter | Action and explanation |
| --- | --- | --- |
| 0:00 | Vaishnavi | Show the recorded label. Explain that the child supplies CAN and UDP and the parent owns vehicle state. Select 1×, press Present, fullscreen and play. |
| 0:15 | Vaishnavi | Point to the amber rejection events at 15–17 s. Each comes from the actual receiver. |
| 0:20 | Vanya | Pause at emergency braking. Explain 18.2 m fused range divided by 10 m/s gives 1.82 s. Show mute, zero target, falling actual speed and the selected obstacle priority. |
| 0:55 | Vaishnavi | Seek to Road closed. Show (4,7), the new route from (0,4), and GPS. Jump to 35 s for the 20 km/h V2V cap and 40 s for expiry. |
| 1:35 | Vanya | Exit Present. Open Systems. Seek to 45, 50, 55, 60 and 65 s. Explain fan hysteresis, latched P0A7E, OBD, refused clear and recovery. Point out 222 accepted frames and six rejections at the end. |
| 2:25 | Vanya | Show Analytics. Hover over speed and SOC, then open Missions. Explain the 70 intervals, final (2,1) and incomplete travel. Run reference checks and explain why ANSI requires separate evidence. |
| 3:10 | Both | Run Sensor failure and click Watchdog active at 12 s. Step forward to recovery. Run Combined faults and show the winning battery fault at 20 s. |
| 4:00 | Vaishnavi | Select Default, Editor, New CSV. Add DRIVER at zero with an evaluator-chosen speed and music bit, then UDP BRAKE at 8. Download and run. Seek to the new message and explain the changed expiry. |
| 4:45 | Vanya | Close with the distinction between measured speed and controller target. This is an educational simulation. |

## Terminal backup

If the page or projector fails, use the second Ubuntu terminal. The first command
shows the original ANSI dashboard. The others produce readable plain text.

```bash
bash run.sh --live
bash run.sh --soc 21 --scenario scenarios/low-battery.csv
bash run.sh --scenario scenarios/sensor-failure.csv
bash run.sh
cat logs/gps.csv
grep -E 'REJECT|CLOSE|PLAN|V2V|DTC|CLEAR' logs/events.log
```

Each terminal run replaces the current drive logs. Run default last to inspect its GPS and events.
