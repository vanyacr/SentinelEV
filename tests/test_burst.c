#include "platform.h"

#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* Optional stress probe. A dropped packet must fail the transaction. */
int main(void)
{
    const size_t sizes[] = {5, 4096, 65507};
    char payload[65508];
    memset(payload, 'X', sizeof payload);
    memcpy(payload, "BRAKE", 5);
    int failed = 0;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        char path[] = "/tmp/sentinelev-burst-XXXXXX";
        int fd = mkstemp(path);
        assert(fd >= 0);
        FILE *file = fdopen(fd, "w");
        assert(file);
        for (int j = 0; j < 255; ++j)
            assert(fprintf(file, "0,UDP,%.*s\n", (int)sizes[i], payload) > 0);
        assert(fputs("0,UDP,BRAKE\n", file) >= 0 && fclose(file) == 0);
        Platform p = PLATFORM_INITIALIZER;
        Vehicle v = VEHICLE_INITIALIZER;
        int rc = platform_start(&p, path);
        int saved = errno;
        assert(unlink(path) == 0);
        if (rc < 0) {
            fprintf(stderr, "platform_start failed: %s\n", strerror(saved));
            return 1;
        }
        int buffer;
        socklen_t len = sizeof buffer;
        assert(getsockopt(p.udp_fd, SOL_SOCKET, SO_RCVBUF, &buffer, &len) == 0);
        rc = platform_collect(&p, &v);
        saved = errno;
        assert(platform_stop(&p) == 0);
        if (rc < 0) {
            assert(v.v2v_until == 0);
            failed = 1;
            fprintf(stderr, "255 x %zu + BRAKE, SO_RCVBUF=%d: %s\n",
                    sizes[i], buffer, strerror(saved));
        } else {
            assert(v.v2v_until == V2V_TICKS);
            printf("255 x %zu + BRAKE, SO_RCVBUF=%d: all accounted for\n", sizes[i], buffer);
        }
    }
    return failed;
}
