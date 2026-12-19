#include "drive.h"
#include "scenario.h"
#include "v2v.h"
#include "can.h"
#include "ipc.h"

#include <arpa/inet.h>
#include <errno.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

enum { REQUEST = 6, HEADER = 8 };

static int fail(int error)
{
    errno = error;
    return -1;
}

static void put16(uint8_t *dst, uint16_t value)
{
    value = htons(value);
    memcpy(dst, &value, sizeof value);
}

static uint16_t get16(const uint8_t *src)
{
    uint16_t value;
    memcpy(&value, src, sizeof value);
    return ntohs(value);
}

static uint32_t get_tick(const uint8_t *src)
{
    uint32_t value;
    memcpy(&value, src, sizeof value);
    return ntohl(value);
}

static int sensor_loop(int requests, int frames, int sender, const Scenario *scenario)
{
    for (;;) {
        /* Parent tasks may take arbitrarily long between transactions. */
        struct pollfd input = {.fd = requests, .events = POLLIN};
        while (poll(&input, 1, -1) < 0)
            if (errno != EINTR)
                return -1;
        uint8_t request[REQUEST];
        Deadline end = ipc_deadline();
        if (end < 0)
            return -1;
        int rc = ipc_read(requests, request, sizeof request, end);
        if (rc != 0)
            return rc == 1 ? 0 : -1;
        uint32_t tick = get_tick(request);
        if (tick > LAST_TICK)
            return fail(EPROTO);

        const Batch *b = &scenario->ticks[tick];
        uint8_t response[HEADER + BATCH_LIMIT * CAN_WIRE_SIZE];
        memcpy(response, request, 4);
        put16(response + 4, b->count);
        put16(response + 6, b->datagrams);
        for (unsigned i = 0; i < b->count; ++i) {
            CanFrame frame = b->frames[i].frame;
            if (frame.id == CAN_SPEED && frame.len == 2)
                memcpy(frame.data, request + 4, 2);
            uint8_t *wire = response + HEADER + i * CAN_WIRE_SIZE;
            if (can_encode(&frame, wire, CAN_WIRE_SIZE) < 0)
                return -1;
            if (b->frames[i].corrupt)
                wire[CAN_WIRE_SIZE - 1] ^= 1;
        }
        for (unsigned i = 0; i < b->datagrams; ++i)
            if (v2v_send(sender, b->messages[i], end) < 0)
                return -1;
        if (ipc_write(frames, response, HEADER + b->count * CAN_WIRE_SIZE, end) < 0)
            return -1;
    }
}

static void close_pair(int pair[2])
{
    int saved = errno;
    close(pair[0]);
    close(pair[1]);
    errno = saved;
}

int platform_start(Platform *p, const char *scenario_path)
{
    if (!p)
        return fail(EINVAL);
    if (p->child != -1 || p->request_fd != -1 || p->frames_fd != -1 || p->udp_fd != -1)
        return fail(EBUSY);

    Scenario *scenario = scenario_load(scenario_path);
    if (!scenario)
        return -1;
    int req[2], resp[2], udp[2];
    if (v2v_pair(udp) < 0)
        goto release;
    if (ipc_pipe(req) < 0)
        goto sockets;
    if (ipc_pipe(resp) < 0)
        goto requests;
    pid_t child = fork();
    if (child < 0) {
        close_pair(resp);
        goto requests;
    }
    if (child == 0) {
        close(req[1]);
        close(resp[0]);
        close(udp[0]);
        int rc = sensor_loop(req[0], resp[1], udp[1], scenario);
        close(req[0]);
        close(resp[1]);
        close(udp[1]);
        scenario_free(scenario);
        _exit(rc == 0 ? 0 : 1);
    }
    close(req[0]);
    close(resp[1]);
    close(udp[1]);
    scenario_free(scenario);
    p->child = child;
    p->request_fd = req[1];
    p->frames_fd = resp[0];
    p->udp_fd = udp[0];
    return 0;

requests:
    close_pair(req);
sockets:
    close_pair(udp);
release: {
        int saved = errno;
        scenario_free(scenario);
        return fail(saved);
    }
}

static int reap(pid_t child, bool aborting)
{
    Deadline end = ipc_deadline();
    int error = end < 0 ? errno : 0;
    int status;
    for (;;) {
        pid_t result = waitpid(child, &status, WNOHANG);
        if (result == child)
            return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : fail(EIO);
        if (result < 0 && errno != EINTR)
            return -1;
        if (aborting || error)
            break;
        int ms = ipc_remaining_ms(end);
        if (ms < 0) {
            error = errno;
            break;
        }
        /* Only teardown waits here. Simulation time never advances on a timer. */
        if (poll(NULL, 0, ms < 5 ? ms : 5) < 0 && errno != EINTR)
            error = errno;
    }
    if (kill(child, SIGKILL) < 0 && errno != ESRCH)
        return -1;
    while (waitpid(child, &status, 0) < 0) {
        if (errno != EINTR)
            return -1;
    }
    return fail(error ? error : EIO);
}

static int shutdown_platform(Platform *p, bool aborting)
{
    int error = 0;
    int fds[] = { p->request_fd, p->frames_fd, p->udp_fd };
    pid_t child = p->child;
    *p = (Platform)PLATFORM_INITIALIZER;
    for (size_t i = 0; i < sizeof fds / sizeof fds[0]; ++i) {
        /* Linux releases the descriptor even if close reports EINTR. */
        if (fds[i] >= 0 && close(fds[i]) < 0 && !error)
            error = errno;
    }
    if (child > 0 && reap(child, aborting) < 0 && !error)
        error = errno;
    return error ? fail(error) : 0;
}

int platform_stop(Platform *p)
{
    return p ? shutdown_platform(p, false) : fail(EINVAL);
}

static int receive_batch(Platform *p, Vehicle *v, Deadline end)
{
    unsigned received = 0;
    bool brake = false;
    if (p->udp_fd >= 0 && v2v_pending(p->udp_fd, p->frames_fd, end, &received, &brake) < 0)
        return -1;
    uint8_t header[HEADER];
    int rc = ipc_read(p->frames_fd, header, HEADER, end);
    if (rc != 0)
        return rc == 1 ? fail(EPIPE) : -1;
    uint16_t count = get16(header + 4), datagrams = get16(header + 6);
    if (get_tick(header) != v->tick || count > BATCH_LIMIT || datagrams > BATCH_LIMIT)
        return fail(EPROTO);
    if (received > datagrams || (datagrams && p->udp_fd < 0))
        return fail(EPROTO);

    can_begin_batch(p);
    for (unsigned i = 0; i < count; ++i) {
        uint8_t wire[CAN_WIRE_SIZE];
        CanFrame frame;
        rc = ipc_read(p->frames_fd, wire, sizeof wire, end);
        if (rc != 0)
            return rc == 1 ? fail(EPIPE) : -1;
        if (can_decode(&frame, wire, sizeof wire) < 0)
            return -1;
        CanStats before = v->can;
        int outcome = platform_dispatch(p, v, &frame);
        if (outcome < 0 || record_frame(v, &before, &frame, outcome) < 0)
            return -1;
    }
    if (p->udp_fd >= 0 && v2v_receive(p->udp_fd, datagrams - received, end, &brake) < 0)
        return -1;
    /* No further response is legal until the next request. */
    struct pollfd next = { .fd = p->frames_fd, .events = POLLIN };
    for (;;) {
        if (ipc_remaining_ms(end) < 0)
            return -1;
        int ready = poll(&next, 1, 0);
        if (ready == 0) {
            if (brake)
                v->v2v_until = v->tick + V2V_TICKS;
            return 0;
        }
        if (ready > 0)
            return fail(next.revents & POLLIN ? EPROTO : EPIPE);
        if (errno != EINTR)
            return -1;
    }
}

int platform_collect(Platform *p, Vehicle *v)
{
    if (!p || p->child <= 0 || p->request_fd < 0 || p->frames_fd < 0)
        return fail(EINVAL);
    if (!v || v->tick > LAST_TICK || !isfinite(v->actual_kmh) ||
        v->actual_kmh < 0 || v->actual_kmh > UINT16_MAX / 100.0) {
        shutdown_platform(p, true);
        return fail(EINVAL);
    }
    uint8_t request[REQUEST];
    uint32_t tick = htonl(v->tick);
    memcpy(request, &tick, sizeof tick);
    put16(request + 4, (uint16_t)(v->actual_kmh * 100.0 + 0.5));
    Deadline end = ipc_deadline();
    if (end < 0 || ipc_write(p->request_fd, request, REQUEST, end) < 0 ||
        receive_batch(p, v, end) < 0) {
        int saved = errno;
        shutdown_platform(p, true);
        return fail(saved);
    }
    return 0;
}
