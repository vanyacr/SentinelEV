#include "can.h"

#include <errno.h>
#include <string.h>

static uint16_t read_u16(const uint8_t *data)
{
    return (uint16_t)((uint16_t)data[0] << 8 | data[1]);
}

static int32_t read_signed(const uint8_t *data)
{
    int32_t value = read_u16(data);
    return value < 32768 ? value : value - 65536;
}

/* Call only after checking len against the payload capacity. */
static uint8_t checksum(const CanFrame *frame)
{
    uint8_t sum = (uint8_t)((frame->id >> 8) ^ frame->id ^ frame->len);
    for (size_t i = 0; i < frame->len; ++i)
        sum ^= frame->data[i];
    return sum;
}

int can_encode(const CanFrame *frame, uint8_t *wire, size_t size)
{
    if (!frame || !wire || size != CAN_WIRE_SIZE || frame->len > sizeof frame->data) {
        errno = EINVAL;
        return -1;
    }
    wire[0] = (uint8_t)(frame->id >> 8);
    wire[1] = (uint8_t)frame->id;
    wire[2] = frame->len;
    memset(wire + 3, 0, sizeof frame->data);
    memcpy(wire + 3, frame->data, frame->len);
    wire[11] = checksum(frame);
    return 0;
}

int can_decode(CanFrame *frame, const uint8_t *wire, size_t size)
{
    if (!frame || !wire || size != CAN_WIRE_SIZE) {
        errno = EINVAL;
        return -1;
    }
    frame->id = read_u16(wire);
    frame->len = wire[2];
    memcpy(frame->data, wire + 3, sizeof frame->data);
    frame->checksum = wire[11];
    return 0;
}

static int driver(Vehicle *v, const CanFrame *f)
{
    v->requested_kmh = read_u16(f->data) / 100.0;
    v->music_requested = f->data[2];
    return 0;
}

static Sample sample(uint32_t tick, double value)
{
    return (Sample){ .value = value, .updated_tick = tick, .valid = true };
}

static int speed(Vehicle *v, const CanFrame *f)
{
    v->sensors.speed_kmh = sample(v->tick, read_u16(f->data) / 100.0);
    return 0;
}

static int range_input(Vehicle *v, const CanFrame *f)
{
    v->sensors.obstacle_present = f->data[0];
    v->sensors.lidar_m = sample(v->tick, read_u16(f->data + 1) / 100.0);
    v->sensors.camera_m = sample(v->tick, read_u16(f->data + 3) / 100.0);
    v->sensors.closing_mps = sample(v->tick, read_signed(f->data + 5) / 100.0);
    return 0;
}

static int temperatures(Vehicle *v, const CanFrame *f)
{
    v->sensors.coolant_c = sample(v->tick, read_signed(f->data) / 10.0);
    v->sensors.battery_c = sample(v->tick, read_signed(f->data + 2) / 10.0);
    return 0;
}

static int clear_request(Vehicle *v, const CanFrame *f)
{
    v->clear_requested = f->data[0] == 1;
    return 0;
}

static int closure(Vehicle *v, const CanFrame *f)
{
    uint8_t row = f->data[0], col = f->data[1];
    v->route.blocked[row][col] = true;
    v->route.dirty = true;
    return 0;
}

static bool valid_payload(const CanFrame *f)
{
    /* Padding is outside the XOR but must be zero on the wire. */
    for (size_t j = f->len; j < sizeof f->data; ++j) {
        if (f->data[j] != 0)
            return false;
    }
    switch (f->id) {
    case CAN_DRIVER: return f->data[2] <= 1;
    case CAN_RANGE: return f->data[0] <= 1;
    case CAN_CLEAR: return f->data[0] == 1;
    case CAN_CLOSURE: return f->data[0] < GRID_SIZE && f->data[1] < GRID_SIZE;
    case CAN_SPEED:
    case CAN_TEMP: return true;
    default: return false;
    }
}

static const FrameRule rules[] = {
    { CAN_DRIVER, 3, driver }, { CAN_SPEED, 2, speed },
    { CAN_RANGE, 7, range_input }, { CAN_TEMP, 4, temperatures },
    { CAN_CLEAR, 1, clear_request }, { CAN_CLOSURE, 2, closure }
};

void can_begin_batch(Platform *p)
{
    memset(p->seen, 0, sizeof p->seen);
}

int platform_dispatch(Platform *p, Vehicle *v, const CanFrame *frame)
{
    if (!p || !v || !frame) {
        errno = EINVAL;
        return -1;
    }
    enum { RULE_COUNT = sizeof rules / sizeof rules[0] };
    _Static_assert(RULE_COUNT == sizeof p->seen / sizeof p->seen[0], "CAN rule count");
    size_t i = 0;
    while (i < RULE_COUNT && rules[i].id != frame->id)
        ++i;

    if (i == RULE_COUNT)
        ++v->can.unknown_id;
    else if (frame->len > sizeof frame->data || frame->len != rules[i].len)
        ++v->can.bad_length;
    else if (checksum(frame) != frame->checksum)
        ++v->can.bad_checksum;
    else if (++p->seen[i] > 5)
        ++v->can.flood;
    else if (!valid_payload(frame))
        ++v->can.bad_value;
    else {
        int result = rules[i].handle(v, frame);
        if (result != 0)
            return result;
        ++v->can.accepted;
        return 0;
    }
    return 1;
}
