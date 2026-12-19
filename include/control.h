#ifndef SENTINELEV_CONTROL_H
#define SENTINELEV_CONTROL_H

#include "vehicle.h"
#include <stdio.h>

/* Planned Vanya interfaces. No definitions in the foundation. */
typedef enum {
    OBD_COOLANT = 0x05, OBD_SPEED = 0x0D, OBD_SOC = 0x5B, OBD_FAULTS = 0x100
} ObdQuery;

int control_watchdog(Vehicle *v);
int control_thermal(Vehicle *v);
int control_fusion(Vehicle *v);
int control_arbitrate(Vehicle *v);
int control_step(Vehicle *v);
int control_obd(const Vehicle *v, ObdQuery query, FILE *out);
void control_free_faults(Vehicle *v);

#endif
