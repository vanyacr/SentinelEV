#include "ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

static Deadline now_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0)
        return -1;
    return (Deadline)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

Deadline ipc_deadline(void)
{
    Deadline now = now_ns();
    return now < 0 ? -1 : now + 2000000000;
}

int ipc_remaining_ms(Deadline end)
{
    Deadline now = now_ns();
    if (now < 0)
        return -1;
    if (now >= end) {
        errno = ETIMEDOUT;
        return -1;
    }
    return (int)((end - now + 999999) / 1000000);
}

int ipc_pipe(int fds[2])
{
    if (pipe(fds) < 0)
        return -1;
    for (int i = 0; i < 2; ++i) {
        int flags = fcntl(fds[i], F_GETFL);
        if (flags < 0 || fcntl(fds[i], F_SETFL, flags | O_NONBLOCK) < 0 ||
            fcntl(fds[i], F_SETFD, FD_CLOEXEC) < 0) {
            int saved = errno;
            close(fds[0]);
            close(fds[1]);
            errno = saved;
            return -1;
        }
    }
    return 0;
}

static int transfer(int fd, uint8_t *in, const uint8_t *out, size_t size, Deadline end)
{
    struct pollfd item = { .fd = fd, .events = out ? POLLOUT : POLLIN };
    size_t done = 0;
    while (done < size) {
        int ms = ipc_remaining_ms(end);
        if (ms < 0)
            return -1;
        int ready = poll(&item, 1, ms);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready < 0)
            return -1;
        if (!ready || ipc_remaining_ms(end) < 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        /* Read through POLLHUP to consume buffered bytes before EOF. */
        ssize_t n = out ? write(fd, out + done, size - done)
                        : read(fd, in + done, size - done);
        if (n < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (n < 0)
            return -1;
        if (n == 0) {
            if (!out && !done)
                return 1;
            errno = EPIPE;
            return -1;
        }
        done += (size_t)n;
    }
    return 0;
}

int ipc_read(int fd, void *buffer, size_t size, Deadline end)
{
    return transfer(fd, buffer, NULL, size, end);
}

int ipc_write(int fd, const void *buffer, size_t size, Deadline end)
{
    /* Consume only a newly generated SIGPIPE, preserving the caller's policy. */
    sigset_t blocked, old, pending;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGPIPE);
    if (sigprocmask(SIG_BLOCK, &blocked, &old) < 0)
        return -1;
    int result = sigpending(&pending);
    if (result == 0) {
        result = transfer(fd, NULL, buffer, size, end);
        if (result < 0 && errno == EPIPE && !sigismember(&pending, SIGPIPE)) {
            const struct timespec zero = {0};
            while (sigtimedwait(&blocked, NULL, &zero) < 0 && errno == EINTR)
                continue;
            errno = EPIPE;
        }
    }
    int saved = errno;
    if (sigprocmask(SIG_SETMASK, &old, NULL) < 0)
        return -1;
    errno = saved;
    return result;
}
