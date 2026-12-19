#include "control.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int invalid_argument(void)
{
    errno = EINVAL;
    return -1;
}

static double clamp(double value, double low, double high)
{
    return value < low ? low : value > high ? high : value;
}

static void flag(Vehicle *v, uint32_t mask, bool active)
{
    if (active)
        v->warnings |= mask;
    else
        v->warnings &= ~mask;
}

static void reset_pid(Vehicle *v)
{
    v->integral = v->previous_error = v->pwm_pct = 0;
    v->pid_ready = false;
}

static void stop(Vehicle *v)
{
    reset_pid(v);
    v->state = STOPPED;
    v->target_kmh = v->actual_kmh = 0;
    v->muted = false;
}

static bool fresh(Sample s, uint32_t now)
{
    return s.valid && isfinite(s.value) && s.updated_tick <= now &&
           now - s.updated_tick < STALE_TICKS;
}

static bool range_ready(const Sensors *s, uint32_t now)
{
    return fresh(s->lidar_m, now) && fresh(s->camera_m, now) &&
           fresh(s->closing_mps, now) && s->lidar_m.value >= 0 &&
           s->camera_m.value >= 0;
}

int control_watchdog(Vehicle *v)
{
    if (!v)
        return invalid_argument();
    const Sensors *s = &v->sensors;
    bool ready = fresh(s->speed_kmh, v->tick) && s->speed_kmh.value >= 0 &&
                 fresh(s->coolant_c, v->tick) && fresh(s->battery_c, v->tick) &&
                 range_ready(s, v->tick);
    flag(v, WARN_STALE, !ready);
    if (!ready)
        stop(v);
    return 0;
}

int control_thermal(Vehicle *v)
{
    if (!v)
        return invalid_argument();
    const Sensors *s = &v->sensors;
    bool coolant_ok = fresh(s->coolant_c, v->tick);
    if (coolant_ok) {
        if (s->coolant_c.value >= 90)
            v->fan_on = true;
        else if (s->coolant_c.value <= 80)
            v->fan_on = false;
    }

    /* Point to the link itself so removal also works at the head. */
    Dtc **link = &v->faults;
    while (*link && strcmp((*link)->code, "P0A7E") != 0)
        link = &(*link)->next;

    bool battery_ok = fresh(s->battery_c, v->tick);
    bool hot = battery_ok && s->battery_c.value > 60;
    if (*link && v->clear_requested && coolant_ok && battery_ok && !hot) {
        Dtc *old = *link;
        *link = old->next;
        free(old);
        flag(v, WARN_BATTERY, false);
        return 0;
    }
    flag(v, WARN_BATTERY, hot || *link != NULL);
    if (v->warnings & WARN_BATTERY)
        stop(v);
    if (hot && !*link) {
        *link = malloc(sizeof **link);
        if (!*link)
            return -1;
        **link = (Dtc){ .code = "P0A7E" };
    }
    return 0;
}

void control_free_faults(Vehicle *v)
{
    while (v && v->faults) {
        Dtc *old = v->faults;
        v->faults = old->next;
        free(old);
    }
}

int control_fusion(Vehicle *v)
{
    if (!v)
        return invalid_argument();
    const Sensors *s = &v->sensors;
    v->fused_m = v->ttc_s = 0;
    v->ttc_valid = false;
    if (s->obstacle_present && range_ready(s, v->tick)) {
        /* Inverse variances 1/0.04 and 1/0.16 give a 4:1 ratio. */
        v->fused_m = (4 * s->lidar_m.value + s->camera_m.value) / 5;
        if (s->closing_mps.value > 0) {
            v->ttc_s = v->fused_m / s->closing_mps.value;
            v->ttc_valid = true;
        }
    }
    flag(v, WARN_OBSTACLE, v->ttc_valid && v->ttc_s < 2);
    return 0;
}

static void refresh_limits(Vehicle *v)
{
    flag(v, WARN_SPEED, v->actual_kmh > 80);
    flag(v, WARN_LOW_SOC, v->soc_pct < 20);
}

int control_arbitrate(Vehicle *v)
{
    if (!v)
        return invalid_argument();
    if (!isfinite(v->requested_kmh) || v->requested_kmh < 0 ||
        !isfinite(v->soc_pct) || !isfinite(v->actual_kmh)) {
        stop(v);
        return invalid_argument();
    }
    refresh_limits(v);
    flag(v, WARN_V2V, v->tick < v->v2v_until);
    if (v->warnings & (WARN_BATTERY | WARN_STALE)) {
        stop(v);
    } else if (v->warnings & WARN_OBSTACLE) {
        reset_pid(v);
        v->state = BRAKE;
        v->target_kmh = 0;
        v->muted = true;
    } else if (v->requested_kmh == 0) {
        stop(v);
    } else {
        v->muted = false;
        v->state = CRUISE;
        v->target_kmh = v->requested_kmh;
        if (v->warnings & (WARN_V2V | WARN_LOW_SOC)) {
            double cap = (v->warnings & WARN_V2V) ? 20 : 30;
            v->state = SLOW;
            v->target_kmh = clamp(v->requested_kmh, 0, cap);
        }
    }
    return 0;
}

static double pid_duty(Vehicle *v)
{
    /* dt = 1 s. Reject integration that pushes farther into saturation. */
    double error = v->target_kmh - v->sensors.speed_kmh.value;
    double derivative = v->pid_ready ? error - v->previous_error : 0;
    double candidate = v->integral + error;
    double duty = 100 * v->target_kmh / 120 + 1.2 * error +
                  0.10 * candidate + 0.05 * derivative;
    if (!((duty > 100 && error > 0) || (duty < 0 && error < 0)))
        v->integral = candidate;
    v->previous_error = error;
    v->pid_ready = true;
    return clamp(duty, 0, 100);
}

int control_step(Vehicle *v)
{
    if (!v)
        return invalid_argument();
    if (v->state == STOPPED) {
        stop(v);
    } else if (v->state == BRAKE) {
        reset_pid(v);
        double lost = v->tick ? clamp(v->actual_kmh, 0, 25) : 0;
        v->actual_kmh -= lost;
        v->soc_pct += 0.02 * lost;
    } else if (v->state == CRUISE || v->state == SLOW) {
        if (v->tick > 0) {
            v->pwm_pct = pid_duty(v);
            double delta = (1.2 * v->pwm_pct - v->actual_kmh) / 4;
            v->actual_kmh += clamp(delta, -15, 12);
            if (v->actual_kmh > 0 && v->pwm_pct > 0) {
                /* 100 A for 10 equivalent seconds from a 50 Ah pack. */
                v->soc_pct -= 100.0 * 100 * 10 / (3600 * 50);
            }
        }
    } else {
        stop(v);
        return invalid_argument();
    }
    v->soc_pct = clamp(v->soc_pct, 0, 100);
    refresh_limits(v);
    return 0;
}

int control_obd(const Vehicle *v, ObdQuery query, FILE *out)
{
    if (!v || !out)
        return invalid_argument();
    int result;
    switch (query) {
    case OBD_SPEED:
        result = fprintf(out, "0x0D speed: %.2f km/h\n", v->actual_kmh);
        break;
    case OBD_COOLANT:
        if (!fresh(v->sensors.coolant_c, v->tick))
            result = fputs("0x05 coolant: unavailable\n", out);
        else
            result = fprintf(out, "0x05 coolant: %.1f C\n", v->sensors.coolant_c.value);
        break;
    case OBD_SOC:
        result = fprintf(out, "0x5B charge: %.2f%%\n", v->soc_pct);
        break;
    case OBD_FAULTS:
        result = fputs(v->faults ? "Faults:" : "Faults: none", out);
        for (const Dtc *d = v->faults; d && result >= 0; d = d->next)
            result = fprintf(out, " %s", d->code);
        if (result >= 0)
            result = fputc('\n', out);
        break;
    default:
        return invalid_argument();
    }
    return result < 0 ? -1 : 0;
}
