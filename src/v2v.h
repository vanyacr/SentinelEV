#ifndef SENTINELEV_V2V_H
#define SENTINELEV_V2V_H

#include "ipc.h"
#include <stdbool.h>

int v2v_pair(int sockets[2]);
int v2v_send(int fd, const char *text, Deadline end);
int v2v_pending(int fd, int frames_fd, Deadline end, unsigned *received, bool *brake);
int v2v_receive(int fd, unsigned count, Deadline end, bool *brake);

#endif
