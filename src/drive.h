#ifndef SENTINELEV_DRIVE_H
#define SENTINELEV_DRIVE_H

#include "platform.h"

int telemetry_write(FILE *out, const Vehicle *v, double used, double recovered);
int drive_live(const char *path, double soc);
int dashboard_frame(const Vehicle *v, FILE *out);
const char *decision_reason(const Vehicle *v);
const char *state_name(VehicleState state);
int events_start(void);
int events_stop(void);
int record_frame(const Vehicle *v, const CanStats *before, const CanFrame *frame, int outcome);
int record(uint32_t tick, const char *kind, const char *fmt, ...);

#endif
