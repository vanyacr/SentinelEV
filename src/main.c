#include "control.h"
#include "platform.h"

#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc != 1) {
        fprintf(stderr, "Usage: %s (foundation only, no simulation options yet)\n", argv[0]);
        return EXIT_FAILURE;
    }

    const Vehicle v = VEHICLE_INITIALIZER;
    const Platform p = PLATFORM_INITIALIZER;
    if (v.state != STOPPED || v.actual_kmh != 0 || v.target_kmh != 0 ||
        v.requested_kmh != 0 || v.pwm_pct != 0 || v.soc_pct != 80 ||
        v.faults || v.sensors.speed_kmh.valid || p.child != -1 ||
        p.request_fd != -1 || p.frames_fd != -1 || p.udp_fd != -1) {
        fputs("Unsafe startup defaults\n", stderr);
        return EXIT_FAILURE;
    }
    puts("SentinelEV foundation only | STOPPED | 0 km/h | PWM 0% | SOC 80%");
    puts("Simulation not implemented. No missions executed.");
    return EXIT_SUCCESS;
}
