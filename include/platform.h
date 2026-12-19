#ifndef SENTINELEV_PLATFORM_H
#define SENTINELEV_PLATFORM_H

#include "vehicle.h"
#include <stdio.h>
#include <sys/types.h>

typedef enum {
    CAN_DRIVER = 0x100, CAN_SPEED = 0x101, CAN_RANGE = 0x120,
    CAN_TEMP = 0x130, CAN_CLEAR = 0x131, CAN_CLOSURE = 0x160
} CanId;

typedef struct {
    uint16_t id;
    uint8_t len, data[8], checksum;
} CanFrame;

typedef int (*FrameHandler)(Vehicle *, const CanFrame *);
typedef struct {
    uint16_t id;
    uint8_t len;
    FrameHandler handle;
} FrameRule;

typedef struct {
    pid_t child;
    int request_fd, frames_fd, udp_fd;
    uint16_t seen[6]; /* FrameRule order, reset per tick */
} Platform;

#define PLATFORM_INITIALIZER { .child = -1, .request_fd = -1, .frames_fd = -1, .udp_fd = -1 }

typedef int (*TaskFn)(Vehicle *);
typedef struct {
    const char *name;
    uint32_t period, first;
    TaskFn run;
} Task;

/* Planned partner interfaces. */
int platform_start(Platform *p, const char *scenario_path);
int platform_collect(Platform *p, Vehicle *v);
int platform_dispatch(Platform *p, Vehicle *v, const CanFrame *frame);
int platform_stop(Platform *p);
int platform_schedule(Vehicle *v, const Task *tasks, size_t count);
int route_plan(Route *route);
int route_step(Vehicle *v);
int gps_write(const Vehicle *v, FILE *out);

/* Planned shared interfaces. */
int drive_run(const char *scenario_path, double initial_soc_pct);
int dashboard_write(const Vehicle *v, FILE *out);
int event_write(uint32_t tick, const char *kind, const char *detail);

#endif
