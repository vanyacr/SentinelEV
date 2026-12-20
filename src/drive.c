#include "drive.h"
#include "control.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    double peak, regenerated, consumed, speed_sum;
    unsigned moves, plans, brake, stopped, slow, cruise, overspeed;
} Stats;

static const Task controls[] = {
    {"watchdog", 1, 0, control_watchdog}, {"thermal", 1, 0, control_thermal},
    {"fusion", 1, 0, control_fusion}, {"arbitrate", 1, 0, control_arbitrate},
    {"step", 1, 0, control_step}
};
static const Task movement = {"route", 5, 5, route_step};

static int navigation(Vehicle *v, Stats *stats)
{
    Route *r = &v->route;
    if (r->dirty) {
        int rc = route_plan(r);
        if (rc < 0)
            return -1;
        ++stats->plans;
        if (record(v->tick, "PLAN", "from=(%d,%d) status=%s moves=%d", r->current.row,
                   r->current.col, rc ? "no-path" : "found", rc ? 0 : r->count - 1) < 0)
            return -1;
    }
    Cell old = r->current;
    if (platform_schedule(v, &movement, 1) < 0)
        return -1;
    if (r->current.row != old.row || r->current.col != old.col) {
        ++stats->moves;
        return record(v->tick, "MOVE", "cell=(%d,%d)", r->current.row, r->current.col);
    }
    return 0;
}

static int observe(const Vehicle *v, VehicleState previous, uint32_t flags,
                   double old_soc, bool old_fan, Stats *stats)
{
    uint32_t t = v->tick;
    if (v->actual_kmh > stats->peak)
        stats->peak = v->actual_kmh;
    if (t)
        stats->speed_sum += v->actual_kmh;
    if (v->soc_pct > old_soc)
        stats->regenerated += v->soc_pct - old_soc;
    else
        stats->consumed += old_soc - v->soc_pct;
    if (v->warnings & WARN_SPEED)
        ++stats->overspeed;
    switch (v->state) {
    case STOPPED: ++stats->stopped; break;
    case BRAKE: ++stats->brake; break;
    case CRUISE: ++stats->cruise; break;
    case SLOW: ++stats->slow; break;
    }
    if (v->state != previous &&
        record(t, "STATE", "%s -> %s", state_name(previous), state_name(v->state)) < 0)
        return -1;
    if ((flags ^ v->warnings) & WARN_BATTERY)
        if (event_write(t, "DTC", v->warnings & WARN_BATTERY ? "P0A7E latched" : "P0A7E cleared") < 0)
            return -1;
    if (v->clear_requested && event_write(t, "CLEAR", v->warnings & WARN_BATTERY ?
            "denied" : flags & WARN_BATTERY ? "accepted" : "no active fault") < 0)
        return -1;
    if (old_fan != v->fan_on && event_write(t, "FAN", v->fan_on ? "on" : "off") < 0)
        return -1;
    if (v->ttc_valid && record(t, "FUSION", "distance=%.2f ttc=%.4f", v->fused_m, v->ttc_s) < 0)
        return -1;
    return record(t, "DECISION", "state=%s request=%.2f target=%.2f actual=%.2f pwm=%.2f "
                  "soc=%.4f delta=%+.4f flags=0x%02" PRIx32 " music=%s fan=%d reason=%s",
                  state_name(v->state), v->requested_kmh, v->target_kmh, v->actual_kmh,
                  v->pwm_pct, v->soc_pct, v->soc_pct - old_soc, v->warnings,
                  !v->music_requested ? "off" : v->muted ? "muted" : "on",
                  v->fan_on, decision_reason(v));
}

static int obd(const Vehicle *v, FILE *out)
{
    const ObdQuery queries[] = {OBD_SPEED, OBD_COOLANT, OBD_SOC, OBD_FAULTS};
    if (fputs("OBD at 60 s\n", out) == EOF)
        return -1;
    for (size_t i = 0; i < sizeof queries / sizeof queries[0]; ++i)
        if (control_obd(v, queries[i], out) < 0)
            return -1;
    return 0;
}

static int summary(FILE *out, const Vehicle *v, const Stats *s, double initial)
{
    Cell c = v->route.current;
    bool reached = c.row == GRID_SIZE - 1 && c.col == GRID_SIZE - 1;
    const CanStats *can = &v->can;
    if (fprintf(out, "Drive summary | %d observations | %d one-second intervals\n"
                "States   CRUISE %u | SLOW %u | BRAKE %u | STOPPED %u\n"
                "Speed    peak %.2f km/h | interval mean %.2f km/h | overspeed ticks %u\n"
                "Charge   %.2f%% -> %.2f%% | used %.4f points | regenerated %.4f points\n"
                "Route    %u plans | %u moves | final (%d,%d) | %s\n"
                "Frames   accepted %" PRIu32 " | rejected %" PRIu32
                " | unknown %" PRIu32 " length %" PRIu32 " flood %" PRIu32
                " checksum %" PRIu32 " value %" PRIu32 "\n",
                LAST_TICK + 1, LAST_TICK, s->cruise, s->slow, s->brake, s->stopped,
                s->peak, s->speed_sum / LAST_TICK, s->overspeed,
                initial, v->soc_pct, s->consumed, s->regenerated, s->plans, s->moves,
                c.row, c.col, reached ? "goal reached" : "travel incomplete",
                can->accepted, can->unknown_id + can->bad_length + can->flood +
                can->bad_checksum + can->bad_value, can->unknown_id, can->bad_length,
                can->flood, can->bad_checksum, can->bad_value) < 0)
        return -1;
    return fflush(out) == EOF ? -1 : 0;
}

static int run(const char *path, double soc, FILE *live)
{
    Vehicle v = VEHICLE_INITIALIZER;
    Platform p = PLATFORM_INITIALIZER;
    Stats stats = {0};
    FILE *gps = NULL;
    FILE *telemetry = NULL;
    const char *export_mode = getenv("SENTINELEV_TELEMETRY");
    const char *component = "initial charge";
    int error = 0;
    if (!isfinite(soc) || soc < 0 || soc > 100) {
        errno = EINVAL;
        goto failed;
    }
    v.soc_pct = soc;
    component = "scenario or transport startup";
    if (platform_start(&p, path) < 0)
        goto failed;
    component = "logs";
    if ((mkdir("logs", 0777) < 0 && errno != EEXIST) || events_start() < 0)
        goto failed;
    gps = fopen("logs/gps.csv", "w");
    if (!gps)
        goto failed;
    struct timespec next;
    component = "live clock";
    if (live && clock_gettime(CLOCK_REALTIME, &next) < 0)
        goto failed;
    if (export_mode && !strcmp(export_mode, "1")) {
        component = "telemetry open";
        telemetry = fopen("logs/telemetry.jsonl", "w");
        if (!telemetry)
            goto failed;
    }
    for (uint32_t t = 0; t <= LAST_TICK; ++t) {
        v.tick = t;
        v.clear_requested = false;
        VehicleState previous = v.state;
        uint32_t flags = v.warnings, expiry = v.v2v_until;
        double old_soc = v.soc_pct;
        bool old_fan = v.fan_on;
        component = "collection";
        if (platform_collect(&p, &v) < 0)
            goto failed;
        if (expiry != v.v2v_until && record(t, "V2V", "BRAKE until=%" PRIu32, v.v2v_until) < 0)
            goto failed;
        component = "control";
        if (platform_schedule(&v, controls, sizeof controls / sizeof controls[0]) < 0)
            goto failed;
        component = "navigation";
        if (navigation(&v, &stats) < 0)
            goto failed;
        component = "OBD";
        if (t == 60 && live != stdout && obd(&v, stdout) < 0)
            goto failed;
        component = "events";
        if (observe(&v, previous, flags, old_soc, old_fan, &stats) < 0)
            goto failed;
        component = "telemetry";
        if (telemetry && telemetry_write(telemetry, &v, stats.consumed, stats.regenerated) < 0)
            goto failed;
        if (t % 5 == 0) {
            component = "dashboard or GPS";
            if ((live != stdout && dashboard_write(&v, stdout) < 0) || gps_write(&v, gps) < 0)
                goto failed;
        }
        if (live) {
            component = "live dashboard";
            if (dashboard_frame(&v, live) < 0 ||
                (t == 60 && (obd(&v, live) < 0 || fflush(live) == EOF)))
                goto failed;
            /* Pace the display against wall time, independent of IPC timeouts. */
            if (t < LAST_TICK) {
                ++next.tv_sec;
                int rc;
                do {
                    rc = clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &next, NULL);
                } while (rc == EINTR);
                if (rc) {
                    errno = rc;
                    goto failed;
                }
            }
        }
    }
    goto cleanup;

failed:
    error = errno ? errno : EIO;
cleanup:
    if (platform_stop(&p) < 0 && !error) {
        error = errno;
        component = "child shutdown";
    }
    if (telemetry && fclose(telemetry) == EOF && !error) {
        error = errno;
        component = "telemetry close";
    }
    if (gps && fclose(gps) == EOF && !error) {
        error = errno;
        component = "GPS close";
    }
    if (events_stop() < 0 && !error) {
        error = errno;
        component = "event close";
    }
    control_free_faults(&v);
    if (!error && (summary(stdout, &v, &stats, soc) < 0 ||
                   (live && live != stdout && summary(live, &v, &stats, soc) < 0))) {
        error = errno;
        component = "summary";
    }
    if (error) {
        v.state = STOPPED;
        v.actual_kmh = v.target_kmh = v.pwm_pct = 0;
        fprintf(stderr, "tick %" PRIu32 " %s: %s\n", v.tick, component, strerror(error));
        errno = error;
        return -1;
    }
    return 0;
}

int drive_run(const char *path, double soc)
{
    return run(path, soc, NULL);
}

int drive_live(const char *path, double soc)
{
    return run(path, soc, isatty(STDOUT_FILENO) ? stdout : stderr);
}
