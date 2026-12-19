#include "drive.h"
#include "platform.h"
#include "gps.h"

#include <errno.h>
#include <inttypes.h>
#include <unistd.h>
/* Explain the selected state, even on the tick SOC crosses its threshold. */
const char *decision_reason(const Vehicle *v)
{
    if (v->warnings & WARN_BATTERY) return "battery fault";
    if (v->warnings & WARN_STALE) return "stale input";
    if (v->state == BRAKE) return "obstacle TTC below 2 s";
    if (v->state == SLOW)
        return v->warnings & WARN_V2V ? "V2V cap 20" : "low SOC cap 30";
    if (v->state == CRUISE) return "driver request";
    return v->requested_kmh == 0 ? "zero request" : "stopped";
}

static int diagnostics(FILE *out, const Vehicle *v)
{
    if (fprintf(out, "Decision %s  |  request %.2f km/h\n", decision_reason(v),
                v->requested_kmh) < 0)
        return -1;
    if (v->ttc_valid) {
        if (fprintf(out, "Obstacle fused %.2f m  |  TTC %.4f s\n", v->fused_m, v->ttc_s) < 0)
            return -1;
    } else if (fputs("Obstacle TTC unavailable\n", out) == EOF)
        return -1;
    if (fputs(v->faults ? "DTC     " : "DTC      none", out) == EOF)
        return -1;
    for (const Dtc *d = v->faults; d; d = d->next)
        if (fprintf(out, " %s", d->code) < 0)
            return -1;
    return fputc('\n', out);
}


const char *state_name(VehicleState state)
{
    switch (state) {
    case STOPPED: return "STOPPED";
    case CRUISE: return "CRUISE";
    case SLOW: return "SLOW";
    case BRAKE: return "BRAKE";
    default: return "UNKNOWN";
    }
}

static int temperature(FILE *out, Sample s, uint32_t tick)
{
    if (!s.valid)
        return fputs("unavailable", out);
    if (s.updated_tick == tick)
        return fprintf(out, "%.1f C", s.value);
    return fprintf(out, "%.1f C (sample at %" PRIu32 " s)", s.value, s.updated_tick);
}

static int warnings(FILE *out, uint32_t mask)
{
    static const struct { uint32_t bit; const char *name; } labels[] = {
        {WARN_SPEED, "overspeed"}, {WARN_LOW_SOC, "low SOC"},
        {WARN_OBSTACLE, "obstacle"}, {WARN_V2V, "V2V"},
        {WARN_BATTERY, "battery fault"}, {WARN_STALE, "stale sensor"}
    };
    if (!mask)
        return fputs("none", out);
    const char *separator = "";
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i) {
        if (mask & labels[i].bit) {
            if (fprintf(out, "%s%s", separator, labels[i].name) < 0)
                return -1;
            separator = ", ";
            mask &= ~labels[i].bit;
        }
    }
    return mask ? fprintf(out, "%sunknown 0x%" PRIx32, separator, mask) : 0;
}

static int position(FILE *out, const Route *route)
{
    Cell c = route->current;
    if (fprintf(out, "Route    (%u,%u) -> (7,7)  |  ", (unsigned)c.row, (unsigned)c.col) < 0)
        return -1;
    if (route->dirty)
        return fputs("planning pending", out);
    if (!route->count)
        return fputs("no path", out);
    if (c.row == GRID_SIZE - 1 && c.col == GRID_SIZE - 1)
        return fputs("at goal", out);
    if (!route->next || route->next >= route->count || route->count > GRID_SIZE * GRID_SIZE)
        return fputs("path unavailable", out);
    return fprintf(out, "%d moves remaining", route->count - route->next);
}

int dashboard_write(const Vehicle *v, FILE *out)
{
    if (v && out && v->tick % 5)
        return 0;
    return dashboard_frame(v, out);
}

int dashboard_frame(const Vehicle *v, FILE *out)
{
    if (!v || !out || v->route.current.row >= GRID_SIZE || v->route.current.col >= GRID_SIZE) {
        errno = EINVAL;
        return -1;
    }
    if (v->tick > LAST_TICK)
        return 0;

    const CanStats *s = &v->can;
    uint64_t rejected = (uint64_t)s->unknown_id + s->bad_length + s->bad_checksum +
                        s->flood + s->bad_value;
    unsigned lat = latitude_units(v->route.current), lon = longitude_units(v->route.current);
    const char *media = !v->music_requested ? "off" : v->muted ? "muted" : "on";
    bool terminal = isatty(fileno(out)) == 1;
    if (fprintf(out, "%sSentinelEV  |  t=%" PRIu32 " s  |  %s%s\n"
                "Drive    actual %.2f km/h  |  target %.2f km/h  |  PWM %.2f%%\n"
                "Energy   SOC %.2f%%  |  coolant ",
                terminal ? "\033[2J\033[H\033[1;36m" : "", v->tick, state_name(v->state),
                terminal ? "\033[0m" : "", v->actual_kmh, v->target_kmh,
                v->pwm_pct, v->soc_pct) < 0 ||
        temperature(out, v->sensors.coolant_c, v->tick) < 0 ||
        fputs("  |  battery ", out) == EOF ||
        temperature(out, v->sensors.battery_c, v->tick) < 0 ||
        fprintf(out, "\nMusic    %s  |  fan %s\nWarnings ", media, v->fan_on ? "on" : "off") < 0 ||
        warnings(out, v->warnings) < 0 || fputc('\n', out) == EOF ||
        diagnostics(out, v) < 0 ||
        position(out, &v->route) < 0 ||
        fprintf(out, "\nGPS      %u.%04u, %u.%04u\n"
                "CAN      accepted %" PRIu32 "  |  rejected %" PRIu64 "\n"
                "         ID %" PRIu32 "  length %" PRIu32 "  XOR %" PRIu32
                "  flood %" PRIu32 "  value %" PRIu32 "\n\n",
                lat / 10000, lat % 10000, lon / 10000, lon % 10000,
                s->accepted, rejected, s->unknown_id, s->bad_length, s->bad_checksum,
                s->flood, s->bad_value) < 0 || fflush(out) == EOF)
        return -1;
    return 0;
}
