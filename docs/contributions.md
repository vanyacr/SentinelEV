# Contribution record

## Vaishnavi Mudhole · platform and security

Feature commit `5178c1bd90d6062c69e23234f09ccb1a6c550d22`.
The platform work covers scenario validation and replay, fork and pipe ownership,
CAN encoding and dispatch, per-ID rate limits, cooperative scheduling, UDP
accounting, A* navigation, GPS and the terminal renderer. It includes the six
platform test programs (five regular suites and one stress probe), scenarios,
build targets and platform study material.

## Vanya · vehicle control and diagnostics

Feature commit `54c5234c9de4018e169fa7430fe7a13f2f985839`.
The control work covers sample freshness, thermal hysteresis, linked-list DTC
management, fusion and TTC, arbitration, PID, speed response, charge consumption,
regeneration and OBD. The control tests exercise thresholds, simultaneous
warnings, saturation, fault removal and the simulated timeline.

## Final integration on Vaishnavi's branch

Both feature histories are retained. The shared work in this PR was prepared
with Codex assistance for review by both students. It connects the CLI,
drive loop, control table, rejection observer, event log, diagnostic display,
GPS lifetime, output capture and analytics. It adds full-process regression
scenarios, QA automation, submission evidence and study material. The Makefile
conflict was resolved by retaining both implementations and their tests.

No changes were made to Vanya's control.c, the feature public headers, existing
unit tests, PID gains, safety thresholds, route costs or UDP limits. The platform
collection loop now reports ordered CAN outcomes to the recorder. The dashboard
adds decision explanations, request speed, TTC, fused range and DTCs.
Both students should review the PR, rehearse the other subsystem and approve
before any merge to main.
