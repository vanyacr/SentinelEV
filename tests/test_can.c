#include "can.h"

#include <assert.h>
#include <errno.h>
#include <string.h>

static CanFrame round_trip(CanFrame input)
{
    uint8_t wire[CAN_WIRE_SIZE];
    CanFrame output;
    assert(can_encode(&input, wire, sizeof wire) == 0);
    assert(can_decode(&output, wire, sizeof wire) == 0);
    assert(output.id == input.id && output.len == input.len);
    assert(memcmp(output.data, input.data, input.len) == 0);
    for (size_t i = input.len; i < 8; ++i)
        assert(output.data[i] == 0);
    return output;
}

static void codec(void)
{
    CanFrame f = { CAN_DRIVER, 3, {0x12, 0x34, 1, 99}, 0 };
    const uint8_t expected[] = {1, 0, 3, 0x12, 0x34, 1, 0, 0, 0, 0, 0, 0x25};
    uint8_t wire[12];
    assert(can_encode(&f, wire, 12) == 0);
    assert(memcmp(wire, expected, 12) == 0);
    assert(can_decode(&f, wire, 11) == -1 && errno == EINVAL);
    assert(can_decode(&f, wire, 13) == -1);
    assert(can_encode(&f, wire, 11) == -1);
    assert(can_encode(NULL, wire, 12) == -1);
    assert(can_decode(&f, NULL, 12) == -1);
    f.len = 9;
    assert(can_encode(&f, wire, 12) == -1 && errno == EINVAL);
    f = round_trip((CanFrame){0xabcd, 0, {1}, 0});
    assert(f.checksum == 0x66);
    f = round_trip((CanFrame){0xabcd, 8, {1,2,3,4,5,6,7,8}, 0});
    assert(f.checksum == 0x66);
}

static void accept(Platform *p, Vehicle *v, CanFrame input)
{
    CanFrame f = round_trip(input);
    uint32_t before = v->can.accepted;
    assert(platform_dispatch(p, v, &f) == 0);
    assert(v->can.accepted == before + 1);
}

static void check_sample(Sample s, uint32_t tick, double value)
{
    assert(s.valid && s.updated_tick == tick && s.value == value);
}

static void valid_frames(void)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    v.route.dirty = false;
    accept(&p, &v, (CanFrame){CAN_DRIVER, 3, {0x0f,0xa0,1}, 0});
    assert(v.requested_kmh == 40 && v.music_requested);
    accept(&p, &v, (CanFrame){CAN_SPEED, 2, {0xff,0xff}, 0});
    check_sample(v.sensors.speed_kmh, 0, 655.35);
    assert(v.actual_kmh == 0 && v.target_kmh == 0 && v.requested_kmh == 40);
    v.tick = 1;
    can_begin_batch(&p);
    accept(&p, &v, (CanFrame){CAN_RANGE, 7, {1,7,8,7,108,0xff,0x9c}, 0});
    assert(v.sensors.obstacle_present);
    check_sample(v.sensors.lidar_m, 1, 18);
    check_sample(v.sensors.camera_m, 1, 19);
    check_sample(v.sensors.closing_mps, 1, -1);
    accept(&p, &v, (CanFrame){CAN_TEMP, 4, {0x80,0,0x7f,0xff}, 0});
    check_sample(v.sensors.coolant_c, 1, -3276.8);
    check_sample(v.sensors.battery_c, 1, 3276.7);
    accept(&p, &v, (CanFrame){CAN_CLEAR, 1, {1}, 0});
    assert(v.clear_requested);
    accept(&p, &v, (CanFrame){CAN_CLOSURE, 2, {4,7}, 0});
    assert(v.route.blocked[4][7] && v.route.dirty);
    accept(&p, &v, (CanFrame){CAN_RANGE, 7, {0}, 0});
    assert(!v.sensors.obstacle_present);
    check_sample(v.sensors.closing_mps, 1, 0);
    assert(v.can.accepted == 7);
}

/* Compare the entire object representation except the one expected counter. */
static void reject(Platform *p, Vehicle *v, CanFrame f, uint32_t *counter)
{
    Vehicle expected;
    ++*counter;
    memcpy(&expected, v, sizeof expected);
    --*counter;
    assert(platform_dispatch(p, v, &f) == 1);
    assert(memcmp(v, &expected, sizeof expected) == 0);
}

static void invalid_frames(void)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    v.tick = 15;
    v.route.dirty = false;
    v.requested_kmh = 90;
    v.sensors.speed_kmh = (Sample){42, 14, true};
    uint8_t wire[12] = {6, 0x66, 255};
    CanFrame f;
    assert(can_decode(&f, wire, 12) == 0);
    reject(&p, &v, f, &v.can.unknown_id);
    f.id = CAN_SPEED;
    reject(&p, &v, f, &v.can.bad_length);
    f.len = 1;
    reject(&p, &v, f, &v.can.bad_length);
    f.len = 2;
    reject(&p, &v, f, &v.can.bad_checksum);
    assert(p.seen[1] == 0);
    f = round_trip((CanFrame){CAN_SPEED, 2, {1,2}, 0});
    f.data[7] = 1;
    reject(&p, &v, f, &v.can.bad_value);
    assert(p.seen[1] == 1);
    const CanFrame invalid[] = {
        {CAN_DRIVER, 3, {1,2,2}, 0}, {CAN_RANGE, 7, {2,1,2}, 0},
        {CAN_CLEAR, 1, {0}, 0}, {CAN_CLEAR, 1, {2}, 0},
        {CAN_CLOSURE, 2, {8,0}, 0}, {CAN_CLOSURE, 2, {0,255}, 0}
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i)
        reject(&p, &v, round_trip(invalid[i]), &v.can.bad_value);
    assert(platform_dispatch(&p, &v, NULL) == -1 && errno == EINVAL);
}

static void flood(void)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    v.tick = 16;
    CanFrame speed = {CAN_SPEED, 2, {0,50}, 0};
    for (int i = 0; i < 5; ++i)
        accept(&p, &v, speed);
    check_sample(v.sensors.speed_kmh, 16, 0.5);
    for (int i = 0; i < 3; ++i)
        reject(&p, &v, round_trip(speed), &v.can.flood);
    assert(p.seen[1] == 8 && v.can.flood == 3);
    accept(&p, &v, (CanFrame){CAN_CLEAR, 1, {1}, 0});
    CanFrame invalid = round_trip((CanFrame){CAN_CLEAR, 1, {0}, 0});
    for (int i = 0; i < 4; ++i)
        reject(&p, &v, invalid, &v.can.bad_value);
    reject(&p, &v, invalid, &v.can.flood);
    invalid.checksum ^= 1;
    reject(&p, &v, invalid, &v.can.bad_checksum);
    assert(p.seen[4] == 6);
    v.tick = 17;
    can_begin_batch(&p);
    assert(p.seen[1] == 0 && p.seen[4] == 0);
    speed.data[1] = 100;
    CanFrame corrupt = round_trip(speed);
    corrupt.checksum ^= 1;
    reject(&p, &v, corrupt, &v.can.bad_checksum);
    accept(&p, &v, speed);
    check_sample(v.sensors.speed_kmh, 17, 1);
    assert(p.seen[1] == 1 && v.can.flood == 4 && v.can.accepted == 7);
}

int main(void)
{
    codec();
    valid_frames();
    invalid_frames();
    flood();
    puts("CAN codec, handlers, rejection precedence and flood tests passed");
    return 0;
}
