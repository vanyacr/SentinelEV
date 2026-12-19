/* Small, single-user loopback gateway. One completed run per POST. */
#define _XOPEN_SOURCE 700
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

enum { MAX_CSV = 128 * 1024, MAX_HEADER = 16384, SLOTS = 16 };
static char binary[PATH_MAX];
static const char *const assets[] = {
    "dashboard/index.html", "dashboard/style.css", "dashboard/app.js",
    "dashboard/views.js", "dashboard/recording.js", "dashboard/car.svg",
    "scenarios/default.csv", "scenarios/low-battery.csv", "scenarios/sensor-failure.csv",
    "scenarios/combined-faults.csv", "scenarios/priority.csv", "scenarios/no-path.csv",
    "scenarios/thresholds.csv", "scenarios/malformed.csv"
};

static void headers(FILE *client, int status, const char *mime)
{
    fprintf(client, "HTTP/1.0 %d %s\r\nContent-Type: %s; charset=utf-8\r\n"
            "Connection: close\r\nCache-Control: no-store\r\n"
            "X-Content-Type-Options: nosniff\r\nCross-Origin-Resource-Policy: same-origin\r\n"
            "Content-Security-Policy: default-src 'self'; style-src 'self' 'unsafe-inline'; "
            "frame-ancestors 'none'; base-uri 'none'; object-src 'none'\r\n\r\n",
            status, status == 200 ? "OK" : "Error", mime);
}

static void error_text(FILE *client, int status, const char *message)
{
    headers(client, status, "text/plain");
    fputs(message, client);
}

static void copy_to(FILE *client, FILE *file)
{
    char data[8192];
    size_t n;
    while ((n = fread(data, 1, sizeof data, file)) && fwrite(data, 1, n, client) == n)
        continue;
}

static void asset(FILE *client, const char *url)
{
    if (!strcmp(url, "/"))
        url = "/dashboard/index.html";
    for (size_t i = 0; i < sizeof assets / sizeof *assets; ++i) {
        const char *path = assets[i];
        if (*url != '/' || strcmp(url + 1, path))
            continue;
        const char *ext = strrchr(path, '.');
        const char *mime = !strcmp(ext, ".js") ? "text/javascript" :
                           !strcmp(ext, ".css") ? "text/css" :
                           !strcmp(ext, ".svg") ? "image/svg+xml" :
                           !strcmp(ext, ".html") ? "text/html" : "text/plain";
        int fd = open(path, O_RDONLY | O_NOFOLLOW);
        FILE *file = fd < 0 ? NULL : fdopen(fd, "r");
        if (!file) {
            if (fd >= 0) close(fd);
            break;
        }
        headers(client, 200, mime);
        copy_to(client, file);
        fclose(file);
        return;
    }
    error_text(client, 404, "Dashboard asset or scenario unavailable.");
}

/* Runs in a private directory. The caller never supplies a file path. */
static void execute(FILE *client, const char *soc, const char *csv, size_t len)
{
    FILE *input = fopen("input.csv", "wx");
    if (!input) goto io_error;
    size_t written = fwrite(csv, 1, len, input);
    if (fclose(input) || written != len) goto io_error;

    pid_t child = fork();
    if (child < 0) goto io_error;
    if (!child) {
        if (!freopen("transcript", "w", stdout) || !freopen("diagnostic", "w", stderr) ||
            setenv("SENTINELEV_TELEMETRY", "1", 1))
            _exit(125);
        execl(binary, binary, "--soc", soc, "--scenario", "input.csv", (char *)NULL);
        _exit(126);
    }
    int status;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) goto io_error;
    if (!WIFEXITED(status) || WEXITSTATUS(status)) {
        error_text(client, 422, "ECU run failed. Check CSV values, tick order and loopback access. ");
        FILE *diagnostic = fopen("diagnostic", "r");
        if (diagnostic) {
            copy_to(client, diagnostic);
            fclose(diagnostic);
        }
        return;
    }

    FILE *snapshots = fopen("logs/telemetry.jsonl", "r");
    FILE *events = fopen("logs/events.log", "r");
    FILE *output = fopen("transcript", "r");
    if (snapshots && events && output) {
        headers(client, 200, "text/plain");
        copy_to(client, snapshots);
        fputs("--EVENTS--\n", client);
        copy_to(client, events);
        fputs("--OUTPUT--\n", client);
        copy_to(client, output);
        fputs("--END--\n", client);
    } else {
        error_text(client, 500, "Missing ECU telemetry or logs. Rebuild with bash dashboard.sh.");
    }
    if (snapshots) fclose(snapshots);
    if (events) fclose(events);
    if (output) fclose(output);
    return;
io_error:
    error_text(client, 500, "Cannot create or execute a private ECU run.");
}

static void replay(FILE *client, const char *soc, const char *body, size_t size)
{
    char *end;
    errno = 0;
    double value = strtod(soc, &end);
    if (errno || end == soc || *end || !isfinite(value) || value < 0 || value > 100 ||
        strlen(soc) > 32 || strspn(soc, "0123456789.+-Ee") != strlen(soc)) {
        error_text(client, 400, "Initial SOC must be a finite number from 0 to 100.");
        return;
    }
    char dir[] = "/tmp/sentinelev-ui-XXXXXX";
    int root = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (root < 0 || !mkdtemp(dir)) {
        if (root >= 0) close(root);
        error_text(client, 500, "Temporary storage unavailable.");
        return;
    }
    if (chdir(dir) == 0) {
        execute(client, soc, body, size);
        unlink("logs/telemetry.jsonl");
        unlink("logs/events.log");
        unlink("logs/gps.csv");
        rmdir("logs");
        unlink("input.csv");
        unlink("transcript");
        unlink("diagnostic");
        if (fchdir(root)) exit(1);
    } else {
        error_text(client, 500, "Cannot access temporary directory.");
    }
    close(root);
    rmdir(dir);
}

static void request(int fd, FILE *client, int port)
{
    struct timeval timeout = {.tv_sec = 3};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
    char buffer[MAX_HEADER + MAX_CSV + 1], *body = NULL;
    size_t n = 0;
    while (n < MAX_HEADER) {
        ssize_t got = recv(fd, buffer + n, MAX_HEADER - n, 0);
        if (got <= 0) return;
        n += got;
        buffer[n] = 0;
        body = strstr(buffer, "\r\n\r\n");
        if (body) break;
    }
    if (!body) goto bad;
    *body = 0;
    body += 4;
    char *save, *line = strtok_r(buffer, "\r\n", &save);
    char method[8], path[256], proto[12], extra;
    if (!line || sscanf(line, "%7s %255s %11s %c", method, path, proto, &extra) != 3)
        goto bad;
    const char *host = NULL, *origin = NULL, *soc = NULL, *length = NULL;
    while ((line = strtok_r(NULL, "\r\n", &save))) {
        char *value = strchr(line, ':');
        if (!value) goto bad;
        *value++ = 0;
        value += strspn(value, " \t");
        if (!strcasecmp(line, "Host") && !host) host = value;
        else if (!strcasecmp(line, "Origin") && !origin) origin = value;
        else if (!strcasecmp(line, "X-Initial-SOC") && !soc) soc = value;
        else if (!strcasecmp(line, "Content-Length") && !length) length = value;
        else if (!strcasecmp(line, "Transfer-Encoding") || !strcasecmp(line, "Content-Length") ||
                 !strcasecmp(line, "Host") || !strcasecmp(line, "Origin") ||
                 !strcasecmp(line, "X-Initial-SOC")) goto bad;
    }
    char ip[48], local[48];
    snprintf(ip, sizeof ip, "http://127.0.0.1:%d", port);
    snprintf(local, sizeof local, "http://localhost:%d", port);
    if (!host || (strcmp(host, ip + 7) && strcmp(host, local + 7)) ||
        (origin && (strncmp(origin, "http://", 7) || strcmp(origin + 7, host)))) {
        error_text(client, 403, "Use the local dashboard URL printed at startup.");
        return;
    }
    if (!strcmp(method, "GET")) {
        asset(client, path);
        return;
    }
    if (strcmp(method, "POST") || strcmp(path, "/run") || !origin || !soc || !length ||
        !*length || strspn(length, "0123456789") != strlen(length)) goto bad;
    unsigned long size = strtoul(length, NULL, 10);
    if (size > MAX_CSV) {
        error_text(client, 413, "Scenario exceeds 128 KiB.");
        return;
    }
    if (!size) goto bad;
    size_t have = n - (size_t)(body - buffer);
    while (have < size) {
        ssize_t got = recv(fd, body + have, size - have, 0);
        if (got <= 0) goto bad;
        have += got;
    }
    if (have != size || memchr(body, 0, size)) goto bad;
    replay(client, soc, body, size);
    return;
bad:
    error_text(client, 400, "Expected a same-origin scenario POST with an initial SOC.");
}

int main(int argc, char **argv)
{
    if (argc != 2 || !*argv[1] || strspn(argv[1], "0123456789") != strlen(argv[1]) ||
        strlen(argv[1]) > 5 || atoi(argv[1]) < 1024 || atoi(argv[1]) > 65535) {
        fputs("Use a port between 1024 and 65535.\n", stderr);
        return 1;
    }
    if (!realpath("build/sentinelev", binary) || access(binary, X_OK)) {
        perror("build/sentinelev");
        return 1;
    }
    int port = atoi(argv[1]);
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    signal(SIGPIPE, SIG_IGN);
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(port),
                                  .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    if (listener < 0 || fcntl(listener, F_SETFD, FD_CLOEXEC) < 0 ||
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) ||
        bind(listener, (struct sockaddr *)&address, sizeof address) || listen(listener, SLOTS)) {
        perror("Cannot start loopback dashboard (try PORT=8790 bash dashboard.sh)");
        return 1;
    }
    printf("SentinelEV dashboard   http://127.0.0.1:%d/   (Ctrl+C to stop)\n", port);
    fflush(stdout);
    /* Ignore idle browser preconnections. Serialize all active ECU runs. */
    struct pollfd pool[SLOTS] = {{listener, POLLIN, 0}};
    for (int i = 1; i < SLOTS; ++i) pool[i].fd = -1;
    for (;;) {
        int count = poll(pool, SLOTS, 3000);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) return 1;
        for (int i = 1; i < SLOTS; ++i) {
            if (pool[i].fd < 0 || (count && !pool[i].revents)) continue;
            int fd = pool[i].fd;
            pool[i].fd = -1;
            FILE *client = fdopen(fd, "w");
            if (client) {
                if (pool[i].revents & POLLIN) request(fd, client, port);
                fclose(client);
            } else close(fd);
        }
        if (pool[0].revents & POLLIN) {
            int fd = accept(listener, NULL, NULL);
            if (fd < 0) continue;
            int i = 1;
            while (i < SLOTS && pool[i].fd >= 0) ++i;
            if (i == SLOTS || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) close(fd);
            else pool[i] = (struct pollfd){fd, POLLIN, 0};
        }
    }
}
