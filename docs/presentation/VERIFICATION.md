# Final polish verification record

Base `318862f` on feature/gui-dashboard was clean. Work is isolated on feature/final-polish. Only presentation, browser verification and documentation changed. No C implementation, public header, scenario file, timing, safety threshold or protocol changed.

## Reproduction and evidence

| Check | Baseline | After polish |
|---|---|---|
| `bash tests/verify.sh` | Passed | Passed |
| Integrated smoke, 16 integration groups and six unit suites | Regular and instrumented passed | Regular and instrumented passed |
| GCC C11, Wall, Wextra, Wpedantic | No warnings observed | No warnings observed |
| ASan, UBSan, leak detection | No reported failures | No reported failures |
| Valgrind with descriptor tracking | Nine passed | Nine passed |
| `node dashboard/browser-test.cjs` with Playwright and Chromium | Original suite passed against the existing local instance on 8787 | Expanded suite passed on a separately launched instance on 18971 |
| `make test-burst` optional pressure probe | Maximum size timed out | Intermittent loss, detailed below |

The first attempted baseline launcher found 8787 already in use. The existing listener was left alone. To reproduce the isolated check, set `PORT=18971` in both terminals. Run `bash dashboard.sh` in one. In the other, with playwright-core available, run `CHROMIUM_PATH=/path/to/chromium node dashboard/browser-test.cjs`. See [setup](../../dashboard/README.md). Chromium was headless on the development host. No physical projector, second laptop, Windows browser or screen reader was tested.

### Terminal and telemetry

An isolated copy initially lacked tests/integration.sh. Including the tests directory corrected the harness. `make -B smoke` passed. `bash run.sh` and `SENTINELEV_TELEMETRY=1 bash run.sh` produced byte-identical stdout, GPS and event files using cmp. The exporter produced 71 JSON lines. `script -qec 'bash run.sh --live' live` produced ANSI output and an identical plain log. Telemetry-enabled instrumented and Valgrind runs matched stdout. Parent and child both reported zero Valgrind errors, no leaks and three standard descriptors each.

### Graphical tests

* All seven mission groups passed. The official CSV and watchdog bonuses passed. The ANSI bonus passed separately in terminal tests. Browser reference checks displayed nine PASS and one NOT VERIFIED, as intended.
* Compared every default speed and charge reading at display precision and every grid position with the corresponding C snapshot. Checked the closure, fused hazard TTC, P0A7E, six rejections, speed and SOC tooltips, keyboard stepping, event seeking, fullscreen and playback.
* Exercised all repository scenarios including priority, thresholds, no path and malformed input. Verified editor save, delete, reset, rejection of an invalid cell, CSV download and repeated custom execution. The first automation attempt still passed two values into the old single argument field. Updated it for separate speed and music fields.
* Executed eight editor examples with the real controller. Checked the low flag, BRAKE state, thermal latch, V2V flag, stale flag, blocked (4,7), three flood rejections and simultaneous battery, obstacle, V2V and charge flags respectively. Checked missing guide observations. Malformed input produced the intended HTTP 422. An intentionally aborted request and a truncated response showed errors. No uncaught page exceptions occurred.
* No document-level horizontal overflow in Cockpit, Systems, Analytics, Missions or Present at 1366×768, 1920×1080, 1280×720, 1024×768 and 390×844. At tick 20 the presentation player fit vertically on all four desktop sizes. Mobile stacks panels and requires scrolling.

## Limitations and disposition

| Finding | Classification | Evidence and decision |
|---|---|---|
| Very large UDP bursts | Actual transport reliability limitation under stress. Aborting on incomplete batches is an assignment requirement. | With a 425984-byte receive buffer the baseline timed out at 255 × 65507 bytes plus BRAKE. Three subsequent full probes succeeded. A fourth timed out at both 4096 and 65507 bytes. Five-byte messages always completed. UDP can lose packets under queue pressure. The result is host-dependent and does not establish the exact drop location. Keep the deadline and counts intact. Reliable pacing or acknowledgement would require coordinated protocol work. |
| Motion at 0% | Expected behaviour under the specified simplified model | A zero-SOC run still capped the 50 km/h request at 30 without V2V. There is no separate depletion stop. Introducing one changes arbitration and requires agreement. |
| Travel incomplete | Expected behaviour and required truthful reporting | Fourteen possible move slots, a detour and stops. Actual end (2,1). A separate extended fixture tests arrival. |
| Several BRAKE messages in one tick | Expected state semantics. Per-packet telemetry is an optional future enhancement. | Two valid messages at tick 2 produced one expiry change to 7. Target was 20 at 2 and back to the low-charge cap of 30 at 7. The receive loop accounts for packets separately from the boolean warning. |
| Browser proof of ANSI | Optional future evidence integration | Live text output is an official bonus. A browser receiving plain stdout cannot attest to terminal escape sequences. Keep the separate terminal test. |

Zero-SOC probe input for `bash run.sh --soc 0 --scenario probe.csv`

```csv
0,DRIVER,50 1
2,UDP,BRAKE
2,UDP,BRAKE
```

## Freeze review

Repeated on feature/final-polish. Regular and instrumented smoke, 16 integration
groups, six unit suites and nine Memcheck runs passed. The separate optional
burst probe passed with 5-byte messages and timed out at 4096 and 65507 bytes.
The Chromium suite on port 18972 passed after adding a regression check for
preserving the last successful custom SOC across scenario switches. The 15
[viva scenarios](../../VIVA_AND_SURPRISE_GUIDE.md) each completed through
run.sh in an isolated directory and matched their selected event checks.
Use the [study guide](../../PROJECT_STUDY_GUIDE.md) and
[presentation script](../../PRESENTATION_GUIDE.md) for the final rehearsal.
