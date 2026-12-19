# SentinelEV project brief

Two PES University B.Tech CSE students are building a Linux EV controller for the SmartEV Challenge. Aim for about 2–3 hours of active work per person during exams. Automate repeatable verification and reserve joint time for integration and a ten-minute demo. The current release establishes interfaces only.

## Drive and acceptance plan

All rows below are future requirements. Each owner writes unit tests for their part. Both students verify the integrated timeline.

| Mission | Owner | Points | Expected evidence |
|---|---|---:|---|
| 1 | Partner + shared display | 10 | Child sends CAN-style frames by pipe. At 0 request 40 km/h and music, enter CRUISE. Every 5 s show actual speed, duty, charge, state, media and warnings. |
| 2 | Vanya | 15 | At 10 request 90. Test PID saturation, actual speed >80 warning, coulomb counting and a separate 21% start that limits target to 30 below 20%. |
| 3 | Vanya | 15 | At 20 fuse 18 m and 19 m to 18.2 m at 10 m/s closing. Check TTC 1.82 s, BRAKE, mute and regeneration. Clear at 30. Test exactly 2 s too. |
| 4 | Partner | 10 | A* at start and from current cell on 0x160 closure of (4,7) at 25. Verify legal steps, stationary holds and GPS rows. |
| 5 | Partner | 5 | Exact loopback UDP BRAKE at 35 limits target to 20 through 39. Test expiry at 40 and malformed packets. |
| 6 | Vanya | 10 | Coolant 95°C at 45 and 78°C at 50. Battery 65°C at 55 forces stop and P0A7E. Read OBD at 60 and deny hot clear. Cool to 40°C and clear at 65. |
| 7 | Partner | 15 | At 15 reject 0x666 and wrong length. At 16 send eight speed frames total, reject last three. At 17 reject bad XOR. |
| Bonus | Partner / shared / Vanya | 4 / 3 / 3 | Scenario CSV replay, live text dashboard, stale sensor watchdog respectively. |

Partner also owns scheduling. Vanya owns arbitration. Shared work includes the event recorder, rejection totals, drive analytics, build, integration and demo. The report earns up to 5 points and surprise round/viva 15. Rehearse predicting a changed distance or temperature before running it. Submit source, run.sh, real output log, gps.csv and a requirement/function/test-result table. Prefer a warning-free build.

## Route map

Transcribed and checked against the route map in assignment image 2. Rows run down from 0 and columns right from 0. A hash is blocked. The closure is applied later.

```text
  01234567
0 ........
1 .####...
2 ....#...
3 ..#.#.#.
4 ..#...#.
5 ..####..
6 ......#.
7 ...#....
```

Start (0,0), goal (7,7). Use four-way unit moves and Manhattan distance. Latitude is 12.9340 + 0.0005 × row and longitude is 77.5340 + 0.0005 × column. There are only 14 scheduled moves even without stops, exactly the Manhattan lower bound. Record the actual final cell and report incomplete travel if short of the goal. Test arrival separately with an extended fixture.
