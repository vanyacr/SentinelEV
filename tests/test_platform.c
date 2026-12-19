#include "can.h"
#include "ipc.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* Link-time fault injection is confined to the unit test executable. */
static int fail_pipe;
static bool fail_fork;
int __real_pipe(int fds[2]);
pid_t __real_fork(void);

int __wrap_pipe(int fds[2])
{
    if (fail_pipe && --fail_pipe == 0) {
        errno = EMFILE;
        return -1;
    }
    return __real_pipe(fds);
}

pid_t __wrap_fork(void)
{
    if (fail_fork) {
        errno = EAGAIN;
        return -1;
    }
    return __real_fork();
}

static void stopped(Platform *p, pid_t pid)
{
    assert(p->child == -1 && p->request_fd == -1 && p->frames_fd == -1 && p->udp_fd == -1);
    assert(waitpid(pid, NULL, WNOHANG) == -1 && errno == ECHILD);
    int fd = open("/dev/null", O_RDONLY);
    assert(fd >= 0 && platform_stop(p) == 0 && fcntl(fd, F_GETFD) >= 0);
    close(fd);
}

static void lifecycle(void)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    assert(platform_stop(NULL) == -1 && errno == EINVAL);
    assert(platform_collect(&p, &v) == -1 && errno == EINVAL);
    assert(platform_start(&p, "scenarios/missing/file.csv") == -1 && errno == ENOENT);
    int first = open("/dev/null", O_RDONLY);
    assert(first >= 0);
    close(first);
    for (int i = 1; i <= 2; ++i) {
        fail_pipe = i;
        assert(platform_start(&p, NULL) == -1 && errno == EMFILE);
        assert(platform_stop(&p) == 0);
    }
    fail_fork = true;
    assert(platform_start(&p, NULL) == -1 && errno == EAGAIN);
    fail_fork = false;
    for (int fd = first; fd < first + 6; ++fd)
        assert(fcntl(fd, F_GETFD) == -1 && errno == EBADF);

    assert(platform_start(&p, NULL) == 0);
    pid_t pid = p.child;
    assert(pid > 0 && platform_start(&p, NULL) == -1 && errno == EBUSY);
    for (unsigned t = 0; t <= LAST_TICK; ++t) {
        v.tick = t;
        v.actual_kmh = t == 70 ? 655.35 : t + 0.126;
        assert(platform_collect(&p, &v) == 0);
        assert(v.tick == t && v.can.accepted == 3 * (t + 1));
        assert(v.sensors.speed_kmh.valid && v.sensors.speed_kmh.updated_tick == t);
        assert(v.sensors.speed_kmh.value == (t == 70 ? 655.35 : (100*t + 13)/100.0));
        assert(v.sensors.lidar_m.valid && !v.sensors.obstacle_present);
        assert(v.sensors.coolant_c.value == 25 && v.sensors.battery_c.updated_tick == t);
        assert(p.seen[1] == 1 && p.seen[2] == 1 && p.seen[3] == 1);
    }
    int req = p.request_fd, resp = p.frames_fd;
    assert(platform_stop(&p) == 0);
    assert(fcntl(req, F_GETFD) < 0 && fcntl(resp, F_GETFD) < 0);
    stopped(&p, pid);

    assert(platform_start(&p, NULL) == 0);
    pid = p.child;
    assert(kill(pid, SIGKILL) == 0);
    struct pollfd response = { .fd = p.frames_fd, .events = POLLIN };
    assert(poll(&response, 1, 2000) == 1);
    assert(platform_collect(&p, &v) == -1 && errno == EPIPE);
    stopped(&p, pid);

    const double invalid[] = {NAN, INFINITY, -1, 656};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        assert(platform_start(&p, NULL) == 0);
        pid = p.child;
        v.actual_kmh = invalid[i];
        assert(platform_collect(&p, &v) == -1 && errno == EINVAL);
        stopped(&p, pid);
    }
}

static int first_task(Vehicle *v) { v->warnings = v->warnings * 10 + 1; return 0; }
static int second_task(Vehicle *v) { v->warnings = v->warnings * 10 + 2; return 0; }
static int failing_task(Vehicle *v) { (void)v; errno = EIO; return -1; }

static void scheduler(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    Task tasks[] = {{"observe", 1, 0, first_task}, {"move", 5, 5, second_task}};
    for (unsigned t = 0; t <= 70; ++t) {
        v.tick = t;
        v.warnings = 0;
        assert(platform_schedule(&v, tasks, 2) == 0);
        assert(v.tick == t && v.warnings == (t && t % 5 == 0 ? 12u : 1u));
    }
    v.tick = 71;
    assert(platform_schedule(&v, tasks, 2) == -1 && errno == EINVAL);
    v.tick = 0;
    v.warnings = 0;
    assert(platform_schedule(&v, NULL, 0) == 0);
    assert(platform_schedule(&v, NULL, 1) == -1);
    assert(platform_schedule(NULL, tasks, 2) == -1);
    tasks[1].period = 0;
    assert(platform_schedule(&v, tasks, 2) == -1 && v.warnings == 0);
    tasks[1].period = 1;
    tasks[1].run = NULL;
    assert(platform_schedule(&v, tasks, 2) == -1 && v.warnings == 0);
    tasks[0].run = failing_task;
    tasks[1].run = second_task;
    tasks[1].first = 0;
    assert(platform_schedule(&v, tasks, 2) == -1 && errno == EIO && !v.warnings);
}

enum Mode { EMPTY, MIXED, MAXIMUM, WRONG, LARGE, UDP_LARGE, UDP, SHORT, EXTRA, TRICKLE };

static void peer(int req, int resp, enum Mode mode)
{
    uint8_t request[6];
    const uint8_t expected[] = {0,0,0,16,0x12,0x34};
    assert(ipc_read(req, request, 6, ipc_deadline()) == 0);
    assert(memcmp(request, expected, 6) == 0);
    uint8_t bytes[8 + 256 * CAN_WIRE_SIZE] = {0,0,0,16};
    size_t size = 8;
    if (mode == WRONG) bytes[3]++;
    if (mode == LARGE) bytes[4] = bytes[5] = 1;
    if (mode == UDP_LARGE) bytes[6] = bytes[7] = 1;
    if (mode == UDP) bytes[7] = 1;
    if (mode == EXTRA) size++;
    if (mode == SHORT) { bytes[5] = 1; size++; }
    if (mode == MIXED || mode == MAXIMUM) {
        unsigned count = mode == MIXED ? 10 : 256;
        bytes[4] = (uint8_t)(count >> 8);
        bytes[5] = (uint8_t)count;
        for (unsigned i = 0; i < count; ++i) {
            CanFrame f = {CAN_SPEED, 2, {0,100}, 0};
            if (i == 0) f.id = 0x666;
            if (i == 1) f.data[1] = 200;
            assert(can_encode(&f, bytes + size, CAN_WIRE_SIZE) == 0);
            size += CAN_WIRE_SIZE;
            if (i == 1) bytes[size - 1] ^= 1;
        }
    }
    if (mode == TRICKLE) {
        for (int i = 0; i < 8; ++i) {
            poll(NULL, 0, 400);
            if (ipc_write(resp, bytes + i, 1, ipc_deadline()) < 0)
                _exit(1);
        }
    } else {
        assert(ipc_write(resp, bytes, size, ipc_deadline()) == 0);
    }
    if (mode != SHORT)
        ipc_read(req, request, 6, ipc_deadline());
    close(req);
    close(resp);
    _exit(0);
}

static void batch(enum Mode mode, int expected_error)
{
    int req[2], resp[2];
    assert(ipc_pipe(req) == 0 && ipc_pipe(resp) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(req[1]);
        close(resp[0]);
        peer(req[0], resp[1], mode);
    }
    close(req[0]);
    close(resp[1]);
    Platform p = PLATFORM_INITIALIZER;
    p.child = pid;
    p.request_fd = req[1];
    p.frames_fd = resp[0];
    p.seen[1] = 5;
    Vehicle v = VEHICLE_INITIALIZER;
    v.tick = 16;
    v.actual_kmh = 46.599;
    Deadline before = ipc_deadline();
    int rc = platform_collect(&p, &v);
    if (expected_error) {
        assert(rc == -1 && errno == expected_error);
        if (mode == TRICKLE) {
            Deadline elapsed = ipc_deadline() - before;
            assert(elapsed >= 1900000000 && elapsed < 3000000000LL);
        }
    } else {
        assert(rc == 0);
        if (mode == EMPTY)
            assert(!p.seen[1] && !v.can.accepted);
        else {
            assert(v.can.unknown_id == 1 && v.can.bad_checksum == 1);
            assert(v.can.accepted == 5 && v.can.flood == (mode == MIXED ? 3u : 249u));
            assert(v.sensors.speed_kmh.value == 1 && v.actual_kmh == 46.599);
        }
        assert(platform_stop(&p) == 0);
    }
    stopped(&p, pid);
}

static volatile sig_atomic_t interrupted;
static void interrupt(int signo) { interrupted = signo; }

static void transfers(void)
{
    int fds[2];
    assert(ipc_pipe(fds) == 0);
    close(fds[0]);
    assert(ipc_write(fds[1], "x", 1, ipc_deadline()) == -1 && errno == EPIPE);
    close(fds[1]);

    struct sigaction action = {.sa_handler = interrupt}, previous;
    sigemptyset(&action.sa_mask);
    assert(sigaction(SIGUSR1, &action, &previous) == 0);
    assert(ipc_pipe(fds) == 0);
    static uint8_t data[1024 * 1024];
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(fds[1]);
        poll(NULL, 0, 30);
        kill(getppid(), SIGUSR1);
        poll(NULL, 0, 30);
        assert(ipc_read(fds[0], data, sizeof data, ipc_deadline()) == 0);
        for (size_t i = 0; i < sizeof data; ++i)
            assert(data[i] == (uint8_t)i);
        close(fds[0]);
        _exit(0);
    }
    close(fds[0]);
    for (size_t i = 0; i < sizeof data; ++i)
        data[i] = (uint8_t)i;
    assert(ipc_write(fds[1], data, sizeof data, ipc_deadline()) == 0);
    close(fds[1]);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(interrupted == SIGUSR1);
    assert(sigaction(SIGUSR1, &previous, NULL) == 0);
}

int main(void)
{
    scheduler();
    lifecycle();
    transfers();
    batch(EMPTY, 0);
    batch(MIXED, 0);
    batch(MAXIMUM, 0);
    batch(WRONG, EPROTO);
    batch(LARGE, EPROTO);
    batch(UDP_LARGE, EPROTO);
    batch(UDP, EPROTO);
    batch(SHORT, EPIPE);
    batch(EXTRA, EPROTO);
    batch(TRICKLE, ETIMEDOUT);
    puts("Platform lifecycle, pipe protocol, CAN batches and scheduler tests passed");
    return 0;
}
