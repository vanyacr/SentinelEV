#include "control.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s failed\n", __func__, __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define NEAR(a, b) CHECK(fabs((a) - (b)) < 1e-8)

static Sample reading(double value, uint32_t tick)
{
    return (Sample){value, tick, true};
}

static void inputs(Vehicle *v, uint32_t tick, bool obstacle, double coolant, double battery)
{
    v->tick = tick;
    v->sensors = (Sensors){
        .speed_kmh = reading(round(v->actual_kmh * 100) / 100, tick),
        .lidar_m = reading(obstacle ? 18 : 0, tick),
        .camera_m = reading(obstacle ? 19 : 0, tick),
        .closing_mps = reading(obstacle ? 10 : 0, tick),
        .obstacle_present = obstacle,
        .coolant_c = reading(coolant, tick),
        .battery_c = reading(battery, tick)
    };
    v->clear_requested = false;
}

static void cycle(Vehicle *v)
{
    CHECK(control_watchdog(v) == 0);
    CHECK(control_thermal(v) == 0);
    CHECK(control_fusion(v) == 0);
    CHECK(control_arbitrate(v) == 0);
    CHECK(control_step(v) == 0);
    CHECK(v->pwm_pct >= 0 && v->pwm_pct <= 100);
    CHECK(v->actual_kmh >= 0 && v->soc_pct >= 0 && v->soc_pct <= 100);
}

static void test_pid_bms(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    v.requested_kmh = 40;
    v.soc_pct = 21;
    inputs(&v, 0, false, 25, 25);
    cycle(&v);
    CHECK(v.state == CRUISE && v.actual_kmh == 0 && !v.pid_ready);
    NEAR(v.soc_pct, 21);
    inputs(&v, 1, false, 25, 25);
    cycle(&v);
    NEAR(v.pwm_pct, 100.0 / 3 + 48 + 4);
    NEAR(v.actual_kmh, 12);
    NEAR(v.soc_pct, 21 - 5.0 / 9);
    inputs(&v, 2, false, 25, 25);
    cycle(&v);
    NEAR(v.pwm_pct, 100.0 / 3 + 1.2 * 28 + 6.8 - 0.6);
    CHECK(v.soc_pct < 20 && (v.warnings & WARN_LOW_SOC) && v.target_kmh == 40);
    inputs(&v, 3, false, 25, 25);
    cycle(&v);
    CHECK(v.state == SLOW && v.target_kmh == 30 && v.requested_kmh == 40);

    v.soc_pct = 20;
    v.requested_kmh = 90;
    v.actual_kmh = 80;
    CHECK(control_arbitrate(&v) == 0);
    CHECK(v.state == CRUISE && v.warnings == 0);
    v.sensors.speed_kmh.value = 0; /* PID uses measured speed, warning uses actual. */
    double integral = v.integral;
    CHECK(control_step(&v) == 0);
    CHECK(v.pwm_pct == 100 && v.integral == integral && (v.warnings & WARN_SPEED));
    double charge = v.soc_pct;
    v.requested_kmh = 5;
    inputs(&v, 4, false, 25, 25);
    cycle(&v);
    CHECK(v.pwm_pct == 0 && v.integral == integral && !(v.warnings & WARN_SPEED));
    NEAR(v.actual_kmh, 75);
    NEAR(v.soc_pct, charge);
    v.requested_kmh = 0;
    cycle(&v);
    CHECK(v.state == STOPPED && !v.pid_ready && v.integral == 0);
    v.requested_kmh = 40;
    v.soc_pct = 0.1;
    inputs(&v, 5, false, 25, 25);
    cycle(&v);
    CHECK(v.soc_pct == 0);
}

static void test_fusion(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    v.requested_kmh = 90;
    v.music_requested = true;
    v.actual_kmh = 31;
    inputs(&v, 20, true, 25, 25);
    cycle(&v);
    NEAR(v.fused_m, 18.2);
    NEAR(v.ttc_s, 1.82);
    CHECK(v.ttc_valid && v.state == BRAKE && v.muted && v.music_requested);
    CHECK(v.actual_kmh == 6 && v.pwm_pct == 0);
    NEAR(v.soc_pct, 80.5);
    inputs(&v, 21, true, 25, 25);
    cycle(&v);
    NEAR(v.soc_pct, 80.62);
    CHECK(v.actual_kmh == 0);
    inputs(&v, 22, true, 25, 25);
    cycle(&v);
    CHECK(v.state == BRAKE && v.muted);
    NEAR(v.soc_pct, 80.62);
    v.sensors.lidar_m.value = v.sensors.camera_m.value = 20;
    cycle(&v);
    CHECK(v.ttc_s == 2 && v.state == CRUISE && !v.muted);
    for (int speed = 0; speed >= -1; --speed) {
        v.sensors.closing_mps.value = speed;
        CHECK(control_fusion(&v) == 0 && !v.ttc_valid && !(v.warnings & WARN_OBSTACLE));
    }
    v.soc_pct = 99.99;
    inputs(&v, 23, true, 25, 25);
    cycle(&v);
    NEAR(v.soc_pct, 100);
}

static void test_priority(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    v.soc_pct = 15;
    v.actual_kmh = 70;
    v.requested_kmh = 90;
    v.v2v_until = 40;
    inputs(&v, 35, true, 90, 65);
    cycle(&v);
    CHECK(v.state == STOPPED && v.actual_kmh == 0 && v.soc_pct == 15 && v.fan_on);
    CHECK(v.warnings == (WARN_LOW_SOC | WARN_V2V | WARN_OBSTACLE | WARN_BATTERY));
    Dtc *fault = v.faults;
    CHECK(fault && !strcmp(fault->code, "P0A7E"));
    inputs(&v, 36, true, 85, 65);
    v.clear_requested = true;
    cycle(&v);
    CHECK(v.faults == fault && !fault->next && v.fan_on);
    inputs(&v, 37, true, 80, 60);
    cycle(&v);
    CHECK(!v.fan_on && v.faults && v.state == STOPPED);
    v.clear_requested = true;
    cycle(&v);
    CHECK(!v.faults && v.state == BRAKE);
    inputs(&v, 38, false, 85, 60);
    cycle(&v);
    CHECK(!v.fan_on && v.state == SLOW && v.target_kmh == 20);
    v.requested_kmh = 10;
    inputs(&v, 39, false, 85, 60);
    cycle(&v);
    CHECK(v.target_kmh == 10);
    v.requested_kmh = 90;
    inputs(&v, 40, false, 85, 60);
    cycle(&v);
    CHECK(v.target_kmh == 30 && !(v.warnings & WARN_V2V));
}

static void test_fault_list(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    Dtc *first = malloc(sizeof *first);
    Dtc *last = malloc(sizeof *last);
    CHECK(first && last);
    *first = (Dtc){ .code = "P0001" };
    *last = (Dtc){ .code = "P0002" };
    v.faults = first;
    inputs(&v, 55, false, 78, 60.1);
    cycle(&v);
    CHECK(first->next && !strcmp(first->next->code, "P0A7E"));
    first->next->next = last;
    inputs(&v, 65, false, 78, 40);
    v.clear_requested = true;
    cycle(&v);
    CHECK(v.faults == first && first->next == last && !last->next);
    CHECK(!(v.warnings & WARN_BATTERY));
    control_free_faults(&v);
}

static void test_watchdog(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    v.requested_kmh = 40;
    cycle(&v);
    CHECK(v.warnings & WARN_STALE);
    inputs(&v, 0, false, 25, 25);
    v.tick = 2;
    cycle(&v);
    CHECK(v.state == CRUISE && v.pwm_pct > 0);
    v.tick = 3;
    cycle(&v);
    CHECK(v.state == STOPPED && v.pwm_pct == 0 && !v.pid_ready);
    Sample *samples[] = {&v.sensors.speed_kmh, &v.sensors.lidar_m, &v.sensors.camera_m,
                         &v.sensors.closing_mps, &v.sensors.coolant_c, &v.sensors.battery_c};
    for (size_t i = 0; i < sizeof samples / sizeof *samples; ++i) {
        inputs(&v, 4, false, 25, 25);
        samples[i]->updated_tick = 1;
        cycle(&v);
        CHECK(v.state == STOPPED && (v.warnings & WARN_STALE));
        *samples[i] = reading(NAN, 4);
        cycle(&v);
        CHECK(v.warnings & WARN_STALE);
        *samples[i] = reading(0, 5);
        cycle(&v);
        CHECK(v.warnings & WARN_STALE);
    }
    inputs(&v, 5, false, 25, 25);
    cycle(&v);
    CHECK(v.state == CRUISE && !(v.warnings & WARN_STALE));
    inputs(&v, 6, false, 25, 65);
    cycle(&v);
    inputs(&v, 10, false, 25, 40);
    v.sensors.battery_c.updated_tick = 7;
    v.clear_requested = true;
    cycle(&v);
    CHECK(v.faults && v.state == STOPPED && (v.warnings & WARN_BATTERY));
    control_free_faults(&v);
    control_free_faults(&v);
    CHECK(!v.faults);
}

static void test_obd(const Vehicle *v)
{
    char *output = NULL;
    size_t size = 0;
    FILE *stream = open_memstream(&output, &size);
    CHECK(stream);
    CHECK(control_obd(v, OBD_SPEED, stream) == 0);
    CHECK(control_obd(v, OBD_COOLANT, stream) == 0);
    CHECK(control_obd(v, OBD_SOC, stream) == 0);
    CHECK(control_obd(v, OBD_FAULTS, stream) == 0);
    CHECK(control_obd(v, (ObdQuery)999, stream) == -1 && errno == EINVAL);
    CHECK(fclose(stream) == 0);
    char expected[160];
    snprintf(expected, sizeof expected, "0x0D speed: 0.00 km/h\n0x05 coolant: 78.0 C\n"
             "0x5B charge: %.2f%%\nFaults: P0A7E\n", v->soc_pct);
    CHECK(size == strlen(expected) && !strcmp(output, expected));
    free(output);
}

static void test_timeline(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    v.music_requested = true;
    for (uint32_t t = 0; t <= 70; ++t) {
        inputs(&v, t, t >= 20 && t < 30, t < 45 ? 25 : t < 50 ? 95 : 78,
               t < 55 ? 25 : t < 65 ? 65 : 40);
        v.requested_kmh = t < 10 ? 40 : 90;
        v.clear_requested = t == 60 || t == 65;
        if (t == 35)
            v.v2v_until = t + V2V_TICKS;
        cycle(&v);
        CHECK(!(v.warnings & WARN_STALE));
        CHECK(v.fan_on == (t >= 45 && t < 50));
        CHECK(v.muted == (t >= 20 && t < 30));
        CHECK((v.faults != NULL) == (t >= 55 && t < 65));
        if (t == 19)
            CHECK(v.actual_kmh > 80 && (v.warnings & WARN_SPEED));
        if (t >= 20 && t < 30)
            CHECK(v.state == BRAKE && v.target_kmh == 0);
        else if (t >= 35 && t < 40)
            CHECK(v.state == SLOW && v.target_kmh == 20);
        else if (t >= 55 && t < 65)
            CHECK(v.state == STOPPED && v.actual_kmh == 0 && v.pwm_pct == 0);
        else
            CHECK(v.state == CRUISE && v.target_kmh == v.requested_kmh);
        if (t == 60)
            test_obd(&v);
        if (t == 30 || t == 65)
            CHECK(v.actual_kmh > 0);
    }
    control_free_faults(&v);
}

int main(void)
{
    test_pid_bms();
    test_fusion();
    test_priority();
    test_fault_list();
    test_watchdog();
    test_timeline();
    puts("PASS: PID/BMS, fusion/regen, arbitration/thermal, watchdog, 71-tick control timeline with OBD");
    return 0;
}
