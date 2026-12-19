#include "scenario.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    CanFrame range, temp;
    bool drop_speed, drop_range, drop_temp, flood;
} Inputs;

static int invalid(void)
{
    errno = EINVAL;
    return -1;
}

/* Decimal fixed point. Discard only insignificant trailing zeroes. */
static int number(const char *s, unsigned places, int low, int high, int *out)
{
    bool negative = *s == '-';
    if (negative && low >= 0)
        return invalid();
    if (negative || *s == '+')
        ++s;
    if (*s < '0' || *s > '9')
        return invalid();
    int n = 0;
    while (*s >= '0' && *s <= '9') {
        n = n * 10 + (*s++ - '0');
        if (n > UINT16_MAX)
            return invalid();
    }
    if (places && *s == '.') {
        ++s;
        if (*s < '0' || *s > '9')
            return invalid();
        while (*s >= '0' && *s <= '9') {
            if (places) {
                n = n * 10 + (*s - '0');
                --places;
            } else if (*s != '0') {
                return invalid();
            }
            ++s;
        }
    }
    while (places > 0) {
        n *= 10;
        --places;
    }
    if (negative)
        n = -n;
    if (*s || n < low || n > high)
        return invalid();
    *out = n;
    return 0;
}

static void pack(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)(value >> 8);
    data[1] = (uint8_t)value;
}

static int append(Batch *b, CanFrame frame, bool corrupt)
{
    if (b->count == BATCH_LIMIT)
        return invalid();
    b->frames[b->count++] = (Transmission){frame, corrupt};
    return 0;
}

static const CanFrame speed = { .id = CAN_SPEED, .len = 2 };

static int attack(Batch *b, Inputs *in, const char *arg)
{
    if (!strcmp(arg, "UNKNOWN"))
        return append(b, (CanFrame){.id = 0x666, .len = 2}, false);
    if (!strcmp(arg, "LENGTH"))
        return append(b, (CanFrame){.id = CAN_SPEED, .len = 1}, false);
    if (!strcmp(arg, "XOR"))
        return append(b, speed, true);
    if (strcmp(arg, "FLOOD"))
        return invalid();
    in->flood = true;
    for (int i = 0; i < 8; ++i)
        if (append(b, speed, false) < 0)
            return -1;
    return 0;
}

static int event(Batch *b, Inputs *in, const char *name, char *args)
{
    if (!*args || strchr(args, ',') || strchr(args, '"'))
        return invalid();
    if (!strcmp(name, "UDP")) {
        if (b->datagrams == BATCH_LIMIT || strlen(args) > 65507)
            return invalid();
        char *text = strdup(args);
        if (!text)
            return -1;
        b->messages[b->datagrams++] = text;
        return 0;
    }

    char *a[4], *save = NULL;
    int count = 0;
    for (char *word = strtok_r(args, " ", &save); word; word = strtok_r(NULL, " ", &save)) {
        if (count == 4)
            return invalid();
        a[count++] = word;
    }
    int x, y, z, w;
    if (count == 1 && !strcmp(name, "ATTACK"))
        return attack(b, in, a[0]);
    if (count == 1 && !strcmp(name, "DROP")) {
        if (!strcmp(a[0], "SPEED")) in->drop_speed = true;
        else if (!strcmp(a[0], "RANGE")) in->drop_range = true;
        else if (!strcmp(a[0], "TEMP")) in->drop_temp = true;
        else return invalid();
        return 0;
    }
    if (count == 1 && !strcmp(name, "CLEAR") && !strcmp(a[0], "1"))
        return append(b, (CanFrame){CAN_CLEAR, 1, {1}, 0}, false);
    if (count == 2 && !strcmp(name, "CLOSE") &&
        !number(a[0], 0, 0, 7, &x) && !number(a[1], 0, 0, 7, &y))
        return append(b, (CanFrame){CAN_CLOSURE, 2, {x, y}, 0}, false);
    if (count == 2 && !strcmp(name, "DRIVER") &&
        !number(a[0], 2, 0, UINT16_MAX, &x) && !number(a[1], 0, 0, 1, &y)) {
        CanFrame driver = {.id = CAN_DRIVER, .len = 3};
        pack(driver.data, x);
        driver.data[2] = (uint8_t)y;
        return append(b, driver, false);
    }
    if (count == 4 && !strcmp(name, "RANGE") &&
        !number(a[0], 0, 0, 1, &x) && !number(a[1], 2, 0, UINT16_MAX, &y) &&
        !number(a[2], 2, 0, UINT16_MAX, &z) && !number(a[3], 2, INT16_MIN, INT16_MAX, &w)) {
        in->range.data[0] = (uint8_t)x;
        pack(in->range.data + 1, y);
        pack(in->range.data + 3, z);
        pack(in->range.data + 5, w);
        return 0;
    }
    if (count == 2 && !strcmp(name, "TEMP") &&
        !number(a[0], 1, INT16_MIN, INT16_MAX, &x) &&
        !number(a[1], 1, INT16_MIN, INT16_MAX, &y)) {
        pack(in->temp.data, x);
        pack(in->temp.data + 2, y);
        return 0;
    }
    return invalid();
}

static int finish(Batch *b, Inputs *in)
{
    if ((!in->drop_speed && !in->flood && append(b, speed, false) < 0) ||
        (!in->drop_range && append(b, in->range, false) < 0) ||
        (!in->drop_temp && append(b, in->temp, false) < 0))
        return -1;
    *in = (Inputs){.range = in->range, .temp = in->temp};
    return 0;
}

static int parse(Scenario *scenario, FILE *file, char **line)
{
    Inputs in = {
        .range = {.id = CAN_RANGE, .len = 7},
        .temp = {CAN_TEMP, 4, {0,250,0,250}, 0}
    };
    int tick = 0;
    size_t capacity = 0;
    bool first = true;
    while (file) {
        ssize_t n = getline(line, &capacity, file);
        if (n < 0) {
            if (ferror(file) || !feof(file))
                return -1;
            break;
        }
        char *s = *line;
        if (n && s[n-1] == '\n') {
            --n;
            if (n && s[n-1] == '\r')
                --n;
        }
        s[n] = 0;
        for (ssize_t i = 0; i < n; ++i)
            if (s[i] < 32 || s[i] > 126)
                return invalid();
        bool header = first && !strcmp(s, "tick,event,args");
        first = false;
        if (header)
            continue;
        char *name = strchr(s, ',');
        if (!name || *s == '+')
            return invalid();
        *name++ = 0;
        char *args = strchr(name, ',');
        if (!args)
            return invalid();
        *args++ = 0;
        int next;
        if (number(s, 0, tick, LAST_TICK, &next) < 0)
            return -1;
        while (tick < next)
            if (finish(&scenario->ticks[tick++], &in) < 0)
                return -1;
        if (event(&scenario->ticks[tick], &in, name, args) < 0)
            return -1;
    }
    for (; tick <= LAST_TICK; ++tick)
        if (finish(&scenario->ticks[tick], &in) < 0)
            return -1;
    return 0;
}

void scenario_free(Scenario *scenario)
{
    if (!scenario)
        return;
    for (int i = 0; i <= LAST_TICK; ++i)
        for (int j = 0; j < scenario->ticks[i].datagrams; ++j)
            free(scenario->ticks[i].messages[j]);
    free(scenario);
}

Scenario *scenario_load(const char *path)
{
    Scenario *scenario = calloc(1, sizeof *scenario);
    if (!scenario)
        return NULL;
    FILE *file = path ? fopen(path, "r") : NULL;
    char *line = NULL;
    int rc = path && !file ? -1 : parse(scenario, file, &line);
    int saved = errno;
    free(line);
    if (file && fclose(file) && rc == 0) {
        saved = errno;
        rc = -1;
    }
    if (rc < 0) {
        scenario_free(scenario);
        errno = saved;
        return NULL;
    }
    return scenario;
}
