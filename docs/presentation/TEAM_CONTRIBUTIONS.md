# Who built what

This record distinguishes assignment responsibility from Git attribution. Compare [the brief](../../MASTER_CONTEXT.md), [integration notes](../contributions.md) and the commits below. The two students should each be able to explain a complete tick.

## Vaishnavi Mudhole · platform and security

`5178c1b`, authored by VaishnaviMudhole, contains platform and security work.

* `src/scenario.c` validates and replays events. `platform.c` and `ipc.c` manage the child, pipes, deadlines and cleanup. `scheduler.c` calls tasks at deterministic ticks.
* `can.c` encodes messages, checks incoming records and dispatches through function pointers. `v2v.c` handles loopback datagrams. These are the input side of missions 1, 5 and 7.
* `navigation.c` and `gps.c` implement mission 4. The platform branch also supplied terminal rendering, scenarios, tests and platform reports.

**Show it.** At tick 16 eight measured-speed records reach the parent. Explain why three fail. At 25 identify the closure, current cell and new route. At 35 distinguish the received warning from Vanya's target decision.

## Vanya · vehicle control and diagnostics

`54c5234`, authored by vanyacr, contains the controller and its unit tests. `0912edb` records the original shared foundation under the same account.

* `src/control.c` owns PID, duty and speed response, battery consumption, regenerative recovery and charge warnings for mission 2.
* Fusion, TTC, braking, mute and priority implement mission 3 and determine how the mission 5 cap interacts with other hazards.
* Fan hysteresis, fault storage, safe clearance and OBD implement mission 6. Sensor freshness implements the watchdog bonus. `tests/test_control.c` exercises these contracts.

**Show it.** At 20 explain why target is zero while actual speed is positive. At 60 explain why the stored code survives. At 65 show the two conditions for clearance.

## Shared integration and additional GUI

The assignment designates drive orchestration, logs, analytics, build and demonstration as shared responsibilities. Merge commits `06aa016` and `b2530a0` preserve both histories. Integration commit `6a8a6bc` on Vaishnavi's account connects the CLI, ordered callbacks, logging, diagnostics, GPS, test automation and reports. The earlier integration record acknowledges Codex assistance. Git authorship alone cannot establish how much discussion, testing or review each student performed.

The optional GUI commits on Vaishnavi's account are `5b085fe` (telemetry), `6f90b1f` (loopback service and cockpit) and `318862f` (browser checks and instructions). This final polish is Codex-assisted work on the separate local branch. It adds presentation tools, editor controls, verification and study material. It keeps the C algorithms and shared interfaces intact.

**Joint handoff.** Vaishnavi explains how a validated range reaches Vehicle. Vanya explains its impact on control. Both read the resulting log together and explain why the browser can pause without pausing the controller. Then swap roles for the watchdog example.

## Verify attribution yourself

```bash
git log --graph --oneline --all
git show --stat 5178c1b
git show --stat 54c5234
git show --stat 6a8a6bc
git log --format='%h %an %s' -- dashboard src/telemetry.c
```
