#ifndef SENTINELEV_SCENARIO_H
#define SENTINELEV_SCENARIO_H

#include "can.h"

enum { BATCH_LIMIT = 256 };

typedef struct {
    CanFrame frame;
    bool corrupt;
} Transmission;

typedef struct {
    Transmission frames[BATCH_LIMIT];
    char *messages[BATCH_LIMIT];
    uint16_t count, datagrams;
} Batch;

typedef struct {
    Batch ticks[LAST_TICK + 1];
} Scenario;

Scenario *scenario_load(const char *path);
void scenario_free(Scenario *scenario);

#endif
