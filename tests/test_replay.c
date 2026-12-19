#include "scenario.h"
#include "v2v.h"

#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* Only this executable injects UDP loss or duplication into the real child. */
static enum { NORMAL, LOSE, DUPLICATE } fault;
ssize_t __real_send(int, const void *, size_t, int);
ssize_t __wrap_send(int fd, const void *data, size_t size, int flags)
{
    if (fault == LOSE)
        return (ssize_t)size;
    if (fault == DUPLICATE)
        assert(__real_send(fd, data, size, flags) == (ssize_t)size);
    return __real_send(fd, data, size, flags);
}

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    assert(f && fputs(text, f) >= 0 && fclose(f) == 0);
}

static void malformed(const char *path)
{
    const char *cases[] = {
        "0,UNKNOWN,1", "71,CLEAR,1", "-1,CLEAR,1", "0.5,CLEAR,1",
        "99999999999999999999,CLEAR,1", "2,UDP,BRAKE\n1,CLEAR,1",
        "0,DRIVER,10", "0,DRIVER,40 1 1", "0,DRIVER,655.36 1",
        "0,DRIVER,0.001 0", "0,DRIVER,nan 0", "0,DRIVER,40 2",
        "0,RANGE,1 -1 2 3", "0,RANGE,0 0 0 -327.69", "0,RANGE,1 1 2 327.68",
        "0,TEMP,3276.8 1", "0,TEMP,-3276.9 0", "0,TEMP,inf 1",
        "0,CLOSE,0 8", "0,CLEAR,0", "0,DROP,OTHER", "0,ATTACK,OTHER",
        "0,UDP,", "0,UDP,\"BRAKE\"", "0,UDP,A,B", "0,UDP,é",
        "0,TEMP", "0,,", "\n", "0,DRIVER,5x 1", "0,CLOSE,1.5 1"
    };
    Platform p = PLATFORM_INITIALIZER;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        write_file(path, cases[i]);
        assert(platform_start(&p, path) == -1 && errno == EINVAL);
        assert(p.child == -1 && p.udp_fd == -1 && p.request_fd == -1);
    }
    assert(platform_start(&p, "scenarios/malformed.csv") < 0 && errno == EINVAL);
    for (int udp = 0; udp < 2; ++udp) {
        FILE *f = fopen(path, "w");
        assert(f);
        for (int i = 0; i < (udp ? 257 : 254); ++i)
            fputs(udp ? "0,UDP,BRAKE\n" : "0,CLEAR,1\n", f);
        assert(fclose(f) == 0);
        assert(platform_start(&p, path) < 0 && errno == EINVAL);
    }
}

static void boundaries(const char *path)
{
    write_file(path, "0,DRIVER,1 0\r\n0,DRIVER,655.35 1\n"
               "0,RANGE,1 0 655.35 -327.68\n0,TEMP,10 11\n0,TEMP,-3276.8 3276.7\n"
               "1,DROP,SPEED\n1,DROP,RANGE\n1,TEMP,30 20\n1,DROP,TEMP\n"
               "2,UDP,BRAKE \n2,UDP,BRAK\n3,UDP,BRAKE\n3,UDP,BRAKEX\n"
               "5,UDP,BRAKE\n70,CLOSE,7 7");
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    assert(platform_start(&p, path) == 0);
    write_file(path, "invalid");
    poll(NULL, 0, 2100); /* Parent idle time is outside the transaction. */
    assert(platform_collect(&p, &v) == 0);
    assert(v.requested_kmh == 655.35 && v.music_requested && v.can.accepted == 5);
    assert(v.sensors.camera_m.value == 655.35 && v.sensors.closing_mps.value == -327.68);
    assert(v.sensors.coolant_c.value == -3276.8 && v.sensors.battery_c.value == 3276.7);
    v.tick = 1;
    assert(platform_collect(&p, &v) == 0 && v.can.accepted == 5);
    assert(!v.sensors.speed_kmh.updated_tick && !v.sensors.lidar_m.updated_tick &&
           !v.sensors.battery_c.updated_tick);
    for (v.tick = 2; v.tick <= 70; ++v.tick) {
        assert(platform_collect(&p, &v) == 0);
        assert(v.sensors.coolant_c.value == 30 && v.sensors.battery_c.updated_tick == v.tick);
        assert(v.sensors.lidar_m.updated_tick == v.tick && v.sensors.speed_kmh.updated_tick == v.tick);
        assert(v.v2v_until == (v.tick < 3 ? 0u : v.tick < 5 ? 8u : 10u));
    }
    assert(v.route.blocked[7][7] && platform_stop(&p) == 0);
}

static void replay(const char *path, Vehicle trace[], bool compare)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    assert(platform_start(&p, path) == 0);
    int fd = p.udp_fd;
    pid_t pid = p.child;
    for (unsigned t = 0; t <= LAST_TICK; ++t) {
        v.tick = t;
        v.actual_kmh = t;
        v.clear_requested = false;
        assert(platform_collect(&p, &v) == 0);
        if (!trace) {
            if (strstr(path, "sensor-failure"))
                assert(v.sensors.speed_kmh.updated_tick == (t >= 10 && t <= 12 ? 9 : t));
            if (strstr(path, "combined") && t == 23)
                assert(v.clear_requested && v.sensors.battery_c.updated_tick == 20 &&
                       v.sensors.battery_c.value == 65 && v.v2v_until == 25);
            continue;
        }
        assert(v.requested_kmh == (t < 10 ? 40 : 90) && v.music_requested);
        assert(v.sensors.speed_kmh.value == t && v.sensors.speed_kmh.updated_tick == t);
        assert(v.can.unknown_id == (t >= 15) && v.can.bad_length == (t >= 15));
        assert(v.can.flood == (t >= 16 ? 3u : 0u) && v.can.bad_checksum == (t >= 17));
        assert(!v.can.bad_value && p.seen[1] == (t == 16 ? 8 : 1));
        assert(v.sensors.obstacle_present == (t >= 20 && t < 30));
        if (t >= 20 && t < 30)
            assert(v.sensors.lidar_m.value == 18 && v.sensors.camera_m.value == 19 &&
                   v.sensors.closing_mps.value == 10);
        assert(v.route.blocked[4][7] == (t >= 25));
        assert(v.v2v_until == (t < 35 ? 0u : 40u));
        assert((t < v.v2v_until) == (t >= 35 && t < 40));
        assert(v.target_kmh == 0 && v.clear_requested == (t == 60 || t == 65));
        assert(v.sensors.coolant_c.value == (t < 45 ? 25 : t < 50 ? 95 : 78));
        assert(v.sensors.battery_c.value == (t < 55 ? 25 : t < 65 ? 65 : 40));
        if (compare) {
            const Vehicle *a = &trace[t];
            assert(a->can.accepted == v.can.accepted && a->v2v_until == v.v2v_until &&
                   a->sensors.speed_kmh.value == v.sensors.speed_kmh.value &&
                   a->sensors.lidar_m.value == v.sensors.lidar_m.value &&
                   a->sensors.camera_m.value == v.sensors.camera_m.value &&
                   a->sensors.closing_mps.value == v.sensors.closing_mps.value);
        } else {
            trace[t] = v;
        }
    }
    if (trace)
        assert(v.can.accepted == 222);
    assert(platform_stop(&p) == 0);
    assert(fcntl(fd, F_GETFD) < 0 && errno == EBADF);
    assert(waitpid(pid, NULL, WNOHANG) < 0 && errno == ECHILD);
}

static void packets(void)
{
    int pair[2];
    assert(v2v_pair(pair) == 0);
    int other = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in dest;
    socklen_t len = sizeof dest;
    assert(other >= 0 && getsockname(pair[0], (struct sockaddr *)&dest, &len) == 0);
    assert(dest.sin_addr.s_addr == htonl(INADDR_LOOPBACK));
    assert(sendto(other, "BRAKE", 5, 0, (struct sockaddr *)&dest, len) == 5);
    close(other);
    char large[4096] = "BRAKE";
    assert(send(pair[1], large, sizeof large, 0) == sizeof large);
    assert(send(pair[1], "BRAKE", 6, 0) == 6);
    assert(send(pair[1], "BRAKE\n", 6, 0) == 6);
    assert(send(pair[1], "BRAKe", 5, 0) == 5);
    assert(send(pair[1], "", 0, 0) == 0);
    bool brake = false;
    assert(v2v_receive(pair[0], 5, ipc_deadline(), &brake) == 0 && !brake);
    close(pair[0]);
    close(pair[1]);
}

static void accounting(const char *path)
{
    FILE *f = fopen(path, "w");
    assert(f);
    for (int i = 0; i < 256; ++i)
        fputs(i == 255 ? "0,UDP,BRAKE\n" : "0,UDP,INVALID\n", f);
    assert(fclose(f) == 0);
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    assert(platform_start(&p, path) == 0);
    assert(platform_collect(&p, &v) == 0 && v.v2v_until == 5);
    assert(platform_stop(&p) == 0);
    write_file(path, "0,UDP,BRAKE\n");
    for (fault = LOSE; fault <= DUPLICATE; ++fault) {
        v.v2v_until = 0;
        assert(platform_start(&p, path) == 0);
        int fd = p.udp_fd;
        pid_t pid = p.child;
        Deadline before = ipc_deadline();
        assert(platform_collect(&p, &v) < 0);
        assert(errno == (fault == LOSE ? ETIMEDOUT : EPROTO));
        if (fault == LOSE)
            assert(ipc_deadline() - before >= 1900000000 && ipc_deadline() - before < 3000000000LL);
        assert(!v.v2v_until && p.child == -1 && p.udp_fd == -1);
        assert(fcntl(fd, F_GETFD) < 0 && errno == EBADF);
        assert(waitpid(pid, NULL, WNOHANG) < 0 && errno == ECHILD);
    }
    fault = NORMAL;
}

int main(void)
{
    char path[] = "/tmp/sentinelev-test-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    malformed(path);
    boundaries(path);
    Vehicle trace[LAST_TICK + 1];
    replay("scenarios/default.csv", trace, false);
    replay("scenarios/default.csv", trace, true);
    replay("scenarios/sensor-failure.csv", NULL, false);
    replay("scenarios/combined-faults.csv", NULL, false);
    replay("scenarios/low-battery.csv", NULL, false);
    packets();
    accounting(path);
    assert(unlink(path) == 0);
    puts("CSV, 71-tick platform replay, Mission 7 frames and UDP tests passed");
    return 0;
}
