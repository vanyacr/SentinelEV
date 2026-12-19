#define _XOPEN_SOURCE 700
#include "../src/drive.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void plain(const Vehicle *v, const char *expected)
{
    Vehicle before;
    memcpy(&before, v, sizeof before);
    char *text = NULL;
    size_t len = 0;
    FILE *out = open_memstream(&text, &len);
    assert(out && dashboard_write(v, out) == 0 && fclose(out) == 0);
    assert(!memcmp(&before, v, sizeof before));
    assert(!strchr(text, '\033') && strstr(text, expected));
    free(text);
}

static void schedule(bool live)
{
    Vehicle v = VEHICLE_INITIALIZER;
    FILE *out = tmpfile();
    assert(out);
    for (unsigned t = 0; t <= 75; ++t) {
        v.tick = t;
        int result = live ? dashboard_frame(&v, out) : dashboard_write(&v, out);
        assert(result == 0);
    }
    rewind(out);
    unsigned count = 0;
    char line[256];
    while (fgets(line, sizeof line, out)) {
        assert(!strchr(line, '\033'));
        unsigned tick;
        if (sscanf(line, "SentinelEV | t=%u", &tick) == 1)
            assert(tick == (live ? 1 : 5) * count++);
    }
    assert(count == (live ? 71u : 15u) && fclose(out) == 0);
}

static void terminal(const Vehicle *v)
{
    int master = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
    assert(master >= 0 && grantpt(master) == 0 && unlockpt(master) == 0);
    FILE *out = fopen(ptsname(master), "w");
    assert(out && isatty(fileno(out)) && dashboard_write(v, out) == 0);
    char text[2048];
    ssize_t n = read(master, text, sizeof text - 1);
    assert(n > 0);
    text[n] = 0;
    assert(strstr(text, "\033[2J") && strstr(text, "\033[0m"));
    assert(fclose(out) == 0 && close(master) == 0);
}

int main(int argc, char **argv)
{
    Vehicle v = VEHICLE_INITIALIZER;
    if (argc == 2 && !strcmp(argv[1], "--preview"))
        return dashboard_write(&v, stdout) == 0 ? 0 : 1;
    schedule(false);
    schedule(true);
    terminal(&v);
    plain(&v, "STOPPED");
    plain(&v, "coolant unavailable");
    plain(&v, "Music    off");
    plain(&v, "Warnings none");
    plain(&v, "planning pending");
    v.tick = 35;
    v.actual_kmh = 37.25;
    v.target_kmh = 20;
    v.state = SLOW;
    v.soc_pct = 19.25;
    v.pwm_pct = 3.5;
    v.sensors.coolant_c = (Sample){-1.5, 35, true};
    v.sensors.battery_c = (Sample){40, 31, true};
    v.music_requested = v.muted = v.fan_on = true;
    v.warnings = 63;
    v.can = (CanStats){222, 1, 1, 1, 3, 0};
    v.route = (Route){.current = {4,1}, .count = 19, .next = 10};
    plain(&v, "t=35 s  |  SLOW");
    plain(&v, "actual 37.25 km/h  |  target 20.00 km/h  |  PWM 3.50%");
    plain(&v, "SOC 19.25%  |  coolant -1.5 C  |  battery 40.0 C (sample at 31 s)");
    plain(&v, "muted  |  fan on");
    plain(&v, "overspeed, low SOC, obstacle, V2V, battery fault, stale sensor");
    plain(&v, "(4,1) -> (7,7)  |  9 moves remaining");
    plain(&v, "12.9360, 77.5345");
    plain(&v, "accepted 222  |  rejected 6");
    plain(&v, "ID 1  length 1  XOR 1  flood 3  value 0");
    v.state = BRAKE;
    v.can.bad_value = UINT32_MAX;
    plain(&v, "BRAKE");
    plain(&v, "rejected 4294967301");
    v.state = CRUISE;
    v.muted = false;
    v.route.count = 0;
    plain(&v, "CRUISE");
    plain(&v, "Music    on");
    plain(&v, "no path");
    v.route = (Route){.current = {7,7}, .next = 1, .count = 1};
    plain(&v, "at goal");
    FILE *full = fopen("/dev/full", "w");
    assert(full && dashboard_write(&v, full) == -1 && errno == ENOSPC);
    fclose(full);
    assert(dashboard_write(NULL, stdout) == -1 && errno == EINVAL);
    assert(dashboard_write(&v, NULL) == -1 && errno == EINVAL);
    v.route.current.row = 8;
    assert(dashboard_write(&v, stdout) == -1 && errno == EINVAL);
    puts("Dashboard schedule, values, plain output, ANSI terminal and error tests passed");
    return 0;
}
