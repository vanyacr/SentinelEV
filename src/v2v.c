#include "v2v.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* Pin both ephemeral ports before fork. The kernel filters unrelated senders. */
int v2v_pair(int sockets[2])
{
    struct sockaddr_in addr[2] = {0};
    sockets[0] = sockets[1] = -1;
    for (int i = 0; i < 2; ++i) {
        int fd = sockets[i] = socket(AF_INET, SOCK_DGRAM, 0);
        addr[i].sin_family = AF_INET;
        addr[i].sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t size = sizeof addr[i];
        if (fd < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 ||
            bind(fd, (struct sockaddr *)&addr[i], size) < 0 ||
            getsockname(fd, (struct sockaddr *)&addr[i], &size) < 0)
            goto error;
    }
    int buffer = 1024 * 1024;
    if (setsockopt(sockets[0], SOL_SOCKET, SO_RCVBUF, &buffer, sizeof buffer) < 0)
        goto error;
    for (int i = 0; i < 2; ++i)
        if (connect(sockets[i], (struct sockaddr *)&addr[1-i], sizeof addr[0]) < 0)
            goto error;
    return 0;
error: {
        int saved = errno;
        for (int i = 0; i < 2; ++i)
            if (sockets[i] >= 0)
                close(sockets[i]);
        errno = saved;
        return -1;
    }
}

static int ready(int fd, short events, Deadline end)
{
    struct pollfd item = {.fd = fd, .events = events};
    for (;;) {
        int ms = ipc_remaining_ms(end);
        if (ms < 0)
            return -1;
        int rc = poll(&item, 1, ms);
        if (rc < 0 && errno != EINTR)
            return -1;
        if (rc > 0)
            return ipc_remaining_ms(end) < 0 ? -1 : 0;
    }
}

int v2v_send(int fd, const char *text, Deadline end)
{
    size_t len = strlen(text);
    while (ready(fd, POLLOUT, end) == 0) {
        ssize_t n = send(fd, text, len, MSG_DONTWAIT);
        if (n == (ssize_t)len)
            return 0;
        if (n >= 0) {
            errno = EIO;
            return -1;
        }
        if (errno != EINTR && errno != EAGAIN)
            return -1;
    }
    return -1;
}

/* Return 1 for any consumed datagram, including a rejected payload. */
static int receive_one(int fd, bool *brake)
{
    char data[5];
    struct iovec iov = {data, sizeof data};
    struct msghdr msg = {.msg_iov = &iov, .msg_iovlen = 1};
    ssize_t n = recvmsg(fd, &msg, MSG_DONTWAIT);
    if (n < 0)
        return errno == EAGAIN ? 0 : -1;
    if (!(msg.msg_flags & MSG_TRUNC) && n == 5 && !memcmp(data, "BRAKE", 5))
        *brake = true;
    return 1;
}

/* The sender writes the header last. Drain queued packets concurrently, but
   keep the count and candidate action local until the header is validated. */
int v2v_pending(int fd, int frames_fd, Deadline end, unsigned *received, bool *brake)
{
    struct pollfd inputs[] = {{frames_fd, POLLIN, 0}, {fd, POLLIN, 0}};
    for (;;) {
        int ms = ipc_remaining_ms(end);
        if (ms < 0)
            return -1;
        int rc = poll(inputs, 2, ms);
        if (rc < 0 && errno != EINTR)
            return -1;
        if (rc <= 0)
            continue;
        if (inputs[0].revents)
            return 0;
        int got = receive_one(fd, brake);
        if (got < 0 && errno != EINTR)
            return -1;
        if (got > 0 && ++*received > 256) {
            errno = EPROTO;
            return -1;
        }
    }
}

int v2v_receive(int fd, unsigned count, Deadline end, bool *brake)
{
    for (;;) {
        if (ipc_remaining_ms(end) < 0)
            return -1;
        if (count && ready(fd, POLLIN, end) < 0)
            return -1;
        int got = receive_one(fd, brake);
        if (got < 0 && errno != EINTR)
            return -1;
        if (!got && !count)
            return 0;
        if (got <= 0)
            continue;
        if (!count) {
            errno = EPROTO;
            return -1;
        }
        --count;
    }
}
