#include "drive.h"

#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int usage(const char *name)
{
    fprintf(stderr, "Usage: %s [--soc 0..100] [--scenario PATH] [--live]\n", name);
    return EXIT_FAILURE;
}

int main(int argc, char **argv)
{
    /* A closed output consumer must take the normal cleanup path. */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("SIGPIPE");
        return EXIT_FAILURE;
    }
    const char *path = NULL;
    bool live = false, have_soc = false;
    double soc = 80;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--soc") && !have_soc && i + 1 < argc) {
            char *end;
            errno = 0;
            const char *s = argv[++i];
            soc = strtod(s, &end);
            if (errno || end == s || *end || !isfinite(soc) || soc < 0 || soc > 100)
                return usage(argv[0]);
            have_soc = true;
        } else if (!strcmp(argv[i], "--scenario") && !path && i + 1 < argc) {
            path = argv[++i];
            if (!*path)
                return usage(argv[0]);
        } else if (!strcmp(argv[i], "--live") && !live) {
            live = true;
        } else {
            return usage(argv[0]);
        }
    }
    if (!path)
        path = "scenarios/default.csv";
    int rc = live && isatty(STDERR_FILENO)
        ? drive_live(path, soc) : drive_run(path, soc);
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
