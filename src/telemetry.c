#include "drive.h"
#include "gps.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>

/* Only the parent writes these snapshots, after the tick's decisions and move. */
static void sample(FILE *out, Sample s, uint32_t tick)
{
    if (!s.valid || !isfinite(s.value) || s.updated_tick > tick) {
        fputs("null", out);
        return;
    }
    fprintf(out, "{\"value\":%.10g,\"tick\":%" PRIu32 ",\"fresh\":%s}",
            s.value, s.updated_tick, tick - s.updated_tick < STALE_TICKS ? "true" : "false");
}

static void cell(FILE *out, Cell c)
{
    fprintf(out, "[%d,%d]", c.row, c.col);
}

/* JSON strings here are controller constants or DTC codes, never scenario text. */
static void string(FILE *out, const char *s)
{
    fputc('"', out);
    for (; *s; ++s) {
        if (*s == '"' || *s == '\\')
            fputc('\\', out);
        if ((unsigned char)*s < 32)
            fprintf(out, "\\u%04x", (unsigned char)*s);
        else
            fputc(*s, out);
    }
    fputc('"', out);
}

int telemetry_write(FILE *out, const Vehicle *v, double used, double recovered)
{
    const Sensors *s = &v->sensors;
    const Route *r = &v->route;
    const CanStats *c = &v->can;
    fprintf(out, "{\"t\":%" PRIu32 ",\"end\":%d,\"state\":", v->tick, LAST_TICK);
    string(out, state_name(v->state));
    fputs(",\"reason\":", out);
    string(out, decision_reason(v));
    fprintf(out, ",\"actual\":%.12g,\"target\":%.12g,\"request\":%.12g,"
            "\"pwm\":%.12g,\"soc\":%.12g,\"used\":%.12g,\"recovered\":%.12g,"
            "\"flags\":%" PRIu32 ",\"music\":%d,\"muted\":%d,\"fan\":%d,"
            "\"until\":%" PRIu32 ",\"clear\":%d,\"present\":%d,\"sensors\":{",
            v->actual_kmh, v->target_kmh, v->requested_kmh, v->pwm_pct, v->soc_pct,
            used, recovered, v->warnings, v->music_requested, v->muted, v->fan_on,
            v->v2v_until, v->clear_requested, s->obstacle_present);
    fputs("\"speed\":", out); sample(out, s->speed_kmh, v->tick);
    fputs(",\"lidar\":", out); sample(out, s->lidar_m, v->tick);
    fputs(",\"camera\":", out); sample(out, s->camera_m, v->tick);
    fputs(",\"closing\":", out); sample(out, s->closing_mps, v->tick);
    fputs(",\"coolant\":", out); sample(out, s->coolant_c, v->tick);
    fputs(",\"battery\":", out); sample(out, s->battery_c, v->tick);
    fputs("},\"fused\":", out);
    /* Range records refresh all three fields atomically. */
    if (s->obstacle_present && s->lidar_m.valid && v->tick - s->lidar_m.updated_tick < STALE_TICKS)
        fprintf(out, "%.12g", v->fused_m);
    else
        fputs("null", out);
    fputs(",\"ttc\":", out);
    if (v->ttc_valid)
        fprintf(out, "%.12g", v->ttc_s);
    else
        fputs("null", out);
    fprintf(out, ",\"can\":{\"accepted\":%" PRIu32 ",\"unknown\":%" PRIu32
            ",\"length\":%" PRIu32 ",\"checksum\":%" PRIu32 ",\"flood\":%" PRIu32
            ",\"value\":%" PRIu32 "},\"dtcs\":[", c->accepted, c->unknown_id,
            c->bad_length, c->bad_checksum, c->flood, c->bad_value);
    for (const Dtc *d = v->faults; d; d = d->next) {
        if (d != v->faults) fputc(',', out);
        string(out, d->code);
    }
    fprintf(out, "],\"lat\":%.4f,\"lon\":%.4f,\"position\":",
            latitude_units(r->current) / 10000.0, longitude_units(r->current) / 10000.0);
    cell(out, r->current);
    fprintf(out, ",\"goal\":[%d,%d],\"next\":%u,\"path\":[",
            GRID_SIZE - 1, GRID_SIZE - 1, (unsigned)r->next);
    for (int i = 0; i < r->count; ++i) {
        if (i) fputc(',', out);
        cell(out, r->path[i]);
    }
    fputs("],\"blocked\":[", out);
    bool first = true;
    for (int i = 0; i < GRID_SIZE; ++i)
        for (int j = 0; j < GRID_SIZE; ++j)
            if (r->blocked[i][j]) {
                if (!first) fputc(',', out);
                cell(out, (Cell){i, j});
                first = false;
            }
    fputs("]}\n", out);
    if (ferror(out)) {
        errno = EIO;
        return -1;
    }
    return 0;
}
