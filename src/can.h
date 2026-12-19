#ifndef SENTINELEV_CAN_INTERNAL_H
#define SENTINELEV_CAN_INTERNAL_H

#include "platform.h"

enum { CAN_WIRE_SIZE = 12 };

/* Platform-private helpers. Call once before each tick's batch, even if empty. */
void can_begin_batch(Platform *p);
/* Encode computes the checksum. Decode preserves malformed fields for dispatch. */
int can_encode(const CanFrame *frame, uint8_t *wire, size_t size);
int can_decode(CanFrame *frame, const uint8_t *wire, size_t size);

#endif
