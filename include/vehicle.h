#ifndef SENTINELEV_VEHICLE_H
#define SENTINELEV_VEHICLE_H

#include <stdbool.h>
#include <stdint.h>

enum { LAST_TICK = 70, GRID_SIZE = 8, STALE_TICKS = 3, V2V_TICKS = 5 };
typedef enum { STOPPED, CRUISE, SLOW, BRAKE } VehicleState;
typedef enum {
    WARN_SPEED    = 1u << 0,
    WARN_LOW_SOC  = 1u << 1,
    WARN_OBSTACLE = 1u << 2,
    WARN_V2V      = 1u << 3,
    WARN_BATTERY  = 1u << 4,
    WARN_STALE    = 1u << 5
} Warning;

typedef struct {
    double value;
    uint32_t updated_tick;
    bool valid;
} Sample;

typedef struct {
    Sample speed_kmh, lidar_m, camera_m, closing_mps, coolant_c, battery_c;
    bool obstacle_present;
} Sensors;

typedef struct Dtc {
    char code[6];
    struct Dtc *next;
} Dtc;

typedef struct { uint8_t row, col; } Cell;
typedef struct {
    Cell current, path[GRID_SIZE * GRID_SIZE];
    uint8_t count, next;
    bool blocked[GRID_SIZE][GRID_SIZE], dirty;
} Route;

typedef struct {
    uint32_t accepted, unknown_id, bad_length, bad_checksum, flood, bad_value;
} CanStats;

typedef struct {
    uint32_t tick, warnings, v2v_until;
    VehicleState state;
    double requested_kmh, target_kmh, actual_kmh, pwm_pct, soc_pct;
    double integral, previous_error, fused_m, ttc_s;
    bool pid_ready, ttc_valid, music_requested, muted, fan_on, clear_requested;
    Sensors sensors;
    Dtc *faults;
    Route route;
    CanStats can;
} Vehicle;

/* Use on a new object only. Zero means STOPPED, no valid samples or commands. */
#define VEHICLE_INITIALIZER { .soc_pct = 80.0, .route = { .dirty = true } }

#endif
