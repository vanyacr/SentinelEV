# Walk the code in execution order

Open each linked file at the indicated line. Excerpts come from this branch. M means mission. Extra denotes the optional GUI. Start at the top for the terminal. For the browser start at dashboard.sh and follow the gateway back to main.

### [run.sh](../../run.sh#L4) · All

Bash builds, rotates existing output and forwards the argument array to the binary. In live terminal mode stdout goes to the plain log while stderr draws the screen.

    make -s all

### [Makefile](../../Makefile#L85) · All

Explicit C sources and headers build build/sentinelev. The optional gui target adds the HTTP server. Test targets compile independent drivers and link only their dependencies.

    gui: $(BIN) build/dashboard-server

### [src/main.c](../../src/main.c#L48) · All

main reads --soc, --scenario and --live. Bad numbers or repeated options produce usage errors. A valid path and finite percentage enter drive_run or drive_live.

    ? drive_live(path, soc) : drive_run(path, soc);

### [include/vehicle.h](../../include/vehicle.h#L58) · All

Vehicle stores intent, state, sensors, PID history, Route, CanStats and Dtc nodes. Initialization makes zero values predictable and samples initially invalid. Only the parent updates it.

    #define VEHICLE_INITIALIZER { .soc_pct = 80.0, .route = { .dirty = true } }

### [include/platform.h](../../include/platform.h#L42) · 1,4,5,7

Platform holds process and descriptor state. Task carries a callback, period and first tick. This header connects the drive to collection, dispatch, navigation and output.

    int platform_collect(Platform *p, Vehicle *v);

### [include/control.h](../../include/control.h#L17) · 2,3,5,6

The callback declarations let the scheduler pass a Vehicle pointer to control functions. Callers check errors. OBD receives a query and output destination.

    int control_arbitrate(Vehicle *v);

### [src/drive.h](../../src/drive.h#L12) · All

Internal declarations share event lifecycle, decision text and telemetry writers. The frame observer compares counters before and after dispatch.

    int record_frame(const Vehicle *v, const CanStats *before, const CanFrame *frame, int outcome);

### [src/drive.c](../../src/drive.c#L166) · All

drive_run and drive_live enter run. It starts Platform and logs, collects one batch, runs the ordered controls, navigation, diagnostics and observe, then exports optional telemetry. It closes resources on failure too. Summary follows successful completion.

    if (platform_schedule(&v, controls, sizeof controls / sizeof controls[0]) < 0)

### [src/scenario.h](../../src/scenario.h#L23) · 1,7 and CSV

Scenario holds batches. A Batch carries transmissions and UDP strings for one tick. Ownership ends with scenario_free.

    Scenario *scenario_load(const char *path);

### [src/scenario.c](../../src/scenario.c#L207) · 1,7 and CSV

scenario_load validates before fork. parse handles tick order. event encodes typed arguments. attack constructs actual malformed records. finish adds heartbeats and preserves range and temperature values for the next tick.

    if (finish(&scenario->ticks[tick++], &in) < 0)

### [src/platform.c](../../src/platform.c#L111) · 1,5,7

platform_start prepares socket endpoints and two pipes. sensor_loop reads the previous actual speed and tick, emits datagrams and sends records. platform_collect and receive_batch check response identity and counts. platform_stop closes and reaps.

    pid_t child = fork();

### [src/ipc.h](../../src/ipc.h#L8) · 1

Deadline represents a fixed finish time passed into exact reads and writes. Both directions share the same transfer conventions.

    typedef int64_t Deadline;

### [src/ipc.c](../../src/ipc.c#L59) · 1

ipc_deadline uses a monotonic clock. transfer waits for readiness, retries interruption and advances the byte offset. A partial transfer does not buy a fresh two seconds.

    int ms = ipc_remaining_ms(end);

### [src/can.h](../../src/can.h#L9) · 1,7

The internal codec declarations connect CAN records to byte arrays. See the payload table below.

    void can_begin_batch(Platform *p);

### [src/can.c](../../src/can.c#L149) · 1,4,7

can_encode and can_decode convert fixed-width fields. can_begin_batch resets per-ID counts. platform_dispatch selects a FrameRule, rejects invalid input and calls the matching handler only after validation. Return 1 means a counted rejection.

    else if (++p->seen[i] > 5)

### [src/v2v.h](../../src/v2v.h#L9) · 5

The receive API carries a packet count and brake result separately. The caller supplies the transaction deadline.

    int v2v_pending(int fd, int frames_fd, Deadline end, unsigned *received, bool *brake);

### [src/v2v.c](../../src/v2v.c#L76) · 5

v2v_pair sets up loopback endpoints. v2v_send transmits literal bytes. v2v_pending drains while awaiting the pipe and v2v_receive accounts for the remainder. The brake indication is a boolean.

    static int receive_one(int fd, bool *brake)

### [src/scheduler.c](../../src/scheduler.c#L22) · All

platform_schedule first rejects invalid tables. It invokes due tasks in array order, using the tick captured before any callbacks.

    if (tick >= task->first && (tick - task->first) % task->period == 0) {

### [src/control.c](../../src/control.c#L125) · 2,3,5,6

control_watchdog tests age, control_thermal maintains fan and faults, control_fusion derives distance and TTC, control_arbitrate chooses a state and control_step applies motor and energy updates. control_obd reads results. control_free_faults releases Dtc nodes.

    v->fused_m = (4 * s->lidar_m.value + s->camera_m.value) / 5;

### [src/navigation.c](../../src/navigation.c#L128) · 4

route_plan uses Node cost, parent and order to reconstruct a path. best_open chooses the lowest score with FIFO ties. A legal route_step checks adjacency, blocks and speed before advancing next. No path returns 1 from planning.

    route->current = next;

### [src/gps.h](../../src/gps.h#L7) · 4

Integer ten-thousandths of a degree keep coordinates consistent across terminal, telemetry and CSV. longitude_units uses the column.

    static inline unsigned latitude_units(Cell c) { return 129340u + 5u * c.row; }

### [src/gps.c](../../src/gps.c#L20) · 4

gps_write takes a stream and current vehicle. It writes the tick, cell and four-decimal coordinates. The drive owns the file lifetime.

    unsigned lat = latitude_units(v->route.current), lon = longitude_units(v->route.current);

### [src/events.c](../../src/events.c#L28) · All

events_start opens the per-drive log. record formats messages. record_frame links CAN outcomes to entries. events_stop completes the file. The browser relies on ordered DECISION lines.

    int event_write(uint32_t tick, const char *kind, const char *detail)

### [src/dashboard.c](../../src/dashboard.c#L11) · 1,6 and text bonus

dashboard_write formats Vehicle observations. decision_reason checks warning bits and selected state. A battery latch takes precedence when explaining a simultaneous watchdog stop.

    if (v->warnings & WARN_BATTERY) return "battery fault";

### [src/telemetry.c](../../src/telemetry.c#L68) · All

telemetry_write consumes a const Vehicle and energy totals. It writes one JSON object per tick, using null for unavailable TTC. Sample tick and freshness are separate from the value.

    if (v->ttc_valid)

### [dashboard.sh](../../dashboard.sh#L8) · Extra

Bash builds gui and replaces itself with the loopback service at the selected port. A compilation failure prevents launch.

    exec ./build/dashboard-server "${PORT:-8787}"

### [dashboard/server.c](../../dashboard/server.c#L94) · Extra

request checks the HTTP request. replay validates charge and isolates a temporary directory. execute runs a fixed executable with separate arguments, waits and returns telemetry, events and stdout. asset allowlists browser files.

    execl(binary, binary, "--soc", soc, "--scenario", "input.csv", (char *)NULL);

### [dashboard/index.html](../../dashboard/index.html#L97) · Extra

HTML supplies named controls, the range slider, panels and native dialogs. app.js binds them after loading.

    <input id="seek" aria-label="Seek recording" type="range" min="0" max="70" step="1" value="0">

### [dashboard/style.css](../../dashboard/style.css#L11) · Extra

CSS defines contrast, focus outlines, grid and responsive presentation rules. Narrow screens stack panels. Reduced motion follows browser preferences.

    :focus-visible{outline:2px solid var(--cyan);outline-offset:3px}

### [dashboard/car.svg](../../dashboard/car.svg#L1) · Extra

Local vector illustration inside the assistance scene. The drawing is a schematic. Its apparent distance has no measurement meaning.

    <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 420 230">

### [dashboard/recording.js](../../dashboard/recording.js#L19) · Extra

requestRun submits CSV and SOC. decode rejects incomplete recordings and extracts events. checks evaluates individual retrospective observations without changing vehicle state.

    if (frames.length!==71 || frames.some((f,t)=> !f || f.t!==t || f.end!==70 ||

### [dashboard/app.js](../../dashboard/app.js#L116) · Extra

record calls the service. start replaces the recording on success. render selects one tick. seek pauses and moves the cursor. validateDraft checks editor fields before submission. The C parser remains authoritative.

    const result=await requestRun(source,soc);

### [dashboard/views.js](../../dashboard/views.js#L92) · Extra

cockpit and systems use the selected snapshot. map draws the visited cells and the remaining exported route. buildCharts and charts draw the series. review and summary use the completed recording.

    const plan=[f.position,...f.path.slice(f.next)];

## Read one transaction by hand

At tick 20 the parent sends four bytes of tick number and two bytes of previous speed in hundredths. The child sends any UDP messages first. The response starts with four bytes of tick, two bytes of CAN count and two bytes of datagram count. Each CAN record carries two ID bytes, a length, eight payload slots and XOR. XOR covers both ID bytes, length and used bytes. Multi-byte fields are big-endian.

| ID | Length | Decode into the controller |
|---|---:|---|
| 0x100 | 3 | Unsigned speed / 100 and music bit |
| 0x101 | 2 | Unsigned measured speed / 100 |
| 0x120 | 7 | Presence, unsigned LiDAR and camera centimetres, signed closing cm/s |
| 0x130 | 4 | Two signed temperatures in tenths of °C |
| 0x131 | 1 | Clear request equal to one |
| 0x160 | 2 | Row and column from zero to seven |

The range distances are 1800 and 1900 cm. `range_input` stores metres. `control_fusion` computes 18.2 m and divides by 10 m/s. `control_arbitrate` selects BRAKE. `control_step` removes 25 km/h. Actual speed is still positive and tick 20 is divisible by five, so `route_step` advances to (0,4). The log, telemetry and scheduled terminal screen now describe the same instant. The browser draws the speed to one decimal place.

## How to find proof

| Test file | What to follow |
|---|---|
| tests/test_can.c | Wire records through ordered rejection and sensor preservation |
| tests/test_control.c | Vehicle fixtures through threshold, fault, control and energy checks |
| tests/test_platform.c | Pipes, lifecycle, scheduler and failure paths |
| tests/test_replay.c | CSV batches, DROP, UDP payloads, missing datagrams and attacks |
| tests/test_navigation.c | Reference breadth-first search compared with A*, holds and GPS |
| tests/test_dashboard.c | Terminal schedule, rendering and output errors |
| tests/test_burst.c | Optional host-dependent datagram stress with three payload sizes |
| tests/integration.sh | Executable, scenarios and logs checked together |
| tests/verify.sh | Rebuild, sanitizers and Valgrind checks |
| dashboard/browser-test.cjs | Chromium drives the real service, compares snapshots and exercises controls |

Use `git grep -n control_arbitrate` to jump from the public declaration to the task table, implementation and tests. Repeat with `platform_collect`. This traces both students' code through the same parent loop.
