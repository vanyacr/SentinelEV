#ifndef SENTINELEV_IPC_INTERNAL_H
#define SENTINELEV_IPC_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

/* Absolute CLOCK_MONOTONIC nanoseconds, shared by all transfers in a batch. */
typedef int64_t Deadline;
Deadline ipc_deadline(void);
int ipc_remaining_ms(Deadline end);
int ipc_pipe(int fds[2]);
/* Nonblocking pipe ends only. Read returns 1 for EOF at a record boundary. */
int ipc_read(int fd, void *buffer, size_t size, Deadline end);
int ipc_write(int fd, const void *buffer, size_t size, Deadline end);

#endif
