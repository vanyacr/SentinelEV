#include "platform.h"

#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static bool same(Cell a, Cell b)
{
    return a.row == b.row && a.col == b.col;
}

static int separation(Cell a, Cell b)
{
    return abs(a.row - b.row) + abs(a.col - b.col);
}

/* Independent breadth-first search with a different neighbor order. */
static int bfs(const Route *r)
{
    if (r->blocked[r->current.row][r->current.col])
        return -1;
    int queue[64], depth[64] = {0};
    int first = 0, end = 1;
    queue[0] = r->current.row * 8 + r->current.col;
    depth[queue[0]] = 1;
    while (first < end) {
        int i = queue[first++];
        if (i == 63)
            return depth[i] - 1;
        int options[] = {i - 8, i + 8, i % 8 ? i - 1 : -1, i % 8 < 7 ? i + 1 : -1};
        for (int k = 0; k < 4; ++k) {
            int j = options[k];
            if (j >= 0 && j < 64 && !depth[j] && !r->blocked[j/8][j%8]) {
                depth[j] = depth[i] + 1;
                queue[end++] = j;
            }
        }
    }
    return -1;
}

static void check_plan(Route *r)
{
    Cell start = r->current;
    int rc = route_plan(r);
    int length = bfs(r);
    assert(!r->dirty && same(start, r->current));
    if (length < 0) {
        assert(rc == 1 && !r->count && !r->next);
        return;
    }
    assert(rc == 0 && r->count == length + 1 && r->next == 1);
    assert(same(start, r->path[0]) && same(r->path[length], (Cell){7,7}));
    for (int i = 0; i <= length; ++i) {
        Cell c = r->path[i];
        assert(c.row < 8 && c.col < 8 && !r->blocked[c.row][c.col]);
        assert(!i || separation(c, r->path[i-1]) == 1);
    }
}

static void paths(void)
{
    Route r = {0};
    check_plan(&r);
    const unsigned masks[] = {0, 0x1e, 0x10, 0x54, 0x44, 0x3c, 0x40, 0x08};
    for (int i = 0; i < 64; ++i)
        assert(r.blocked[i/8][i%8] == !!(masks[i/8] & (1u << (i%8))));
    assert(r.count == 15);
    for (int i = 0; i < 8; ++i) {
        assert(same(r.path[i], (Cell){0,i}));
        assert(same(r.path[7+i], (Cell){i,7}));
    }
    for (int start = 0; start < 64; ++start) {
        for (int closure = -1; closure < 64; ++closure) {
            Route trial = {.current = {start/8, start%8}};
            if (closure >= 0)
                trial.blocked[closure/8][closure%8] = true;
            check_plan(&trial);
            Route again = trial;
            check_plan(&again);
            assert(again.count == trial.count);
            for (int i = 0; i < trial.count; ++i)
                assert(same(again.path[i], trial.path[i]));
        }
    }
}

static void movement(void)
{
    Vehicle v = VEHICLE_INITIALIZER;
    check_plan(&v.route);
    v.actual_kmh = 0.01;
    for (unsigned t = 0; t <= LAST_TICK; ++t) {
        v.tick = t;
        assert(route_step(&v) == 0 && v.actual_kmh == 0.01);
        assert(same(v.route.current, v.route.path[t/5]));
    }
    assert(same(v.route.current, (Cell){7,7}));
    check_plan(&v.route);
    assert(v.route.count == 1 && route_step(&v) == 0);
    assert(same(v.route.current, (Cell){7,7}));

    v.route = (Route){0};
    v.tick = 5;
    check_plan(&v.route);
    v.route.blocked[0][1] = v.route.blocked[1][0] = true;
    v.route.dirty = true;
    assert(route_step(&v) == 0 && v.route.next == 1);
    check_plan(&v.route);
    assert(!v.route.count && route_step(&v) == 0 && same(v.route.current, (Cell){0,0}));
    v.route.blocked[1][0] = false;
    check_plan(&v.route);
    assert(route_step(&v) == 0 && same(v.route.current, (Cell){1,0}));
    v.route.path[v.route.next] = (Cell){7,7};
    assert(route_step(&v) == -1 && errno == EINVAL);
    v.route.path[v.route.next] = (Cell){255,0};
    assert(route_step(&v) == -1 && errno == EINVAL);
    v.route.current.row = 8;
    assert(route_plan(&v.route) == -1 && errno == EINVAL);
    assert(route_step(&v) == -1 && gps_write(&v, stdout) == -1);
    v.route.current = (Cell){0,255};
    assert(route_plan(&v.route) == -1 && gps_write(&v, stdout) == -1);
    assert(route_plan(NULL) == -1 && route_step(NULL) == -1);
    assert(gps_write(NULL, stdout) == -1 && gps_write(&v, NULL) == -1);
}

static void show(const Route *r)
{
    for (int i = 0; i < r->count; ++i)
        printf("(%d,%d)%s", r->path[i].row, r->path[i].col, i+1 == r->count ? "\n" : " ");
}

static void replay(const char *path)
{
    Platform p = PLATFORM_INITIALIZER;
    Vehicle v = VEHICLE_INITIALIZER;
    assert(platform_start(&p, "scenarios/default.csv") == 0);
    FILE *out = path ? fopen(path, "w+") : tmpfile();
    assert(out);
    Cell positions[15];
    for (unsigned t = 0; t <= LAST_TICK; ++t) {
        v.tick = t;
        v.clear_requested = false;
        assert(platform_collect(&p, &v) == 0);
        assert(v.route.dirty == (t == 0 || t == 25));
        assert(v.route.blocked[4][7] == (t >= 25));
        if (t == 25) {
            assert(p.seen[5] == 1 && same(v.route.current, (Cell){0,4}));
            assert(same(v.route.path[11], (Cell){4,7}));
        }
        if (v.route.dirty) {
            check_plan(&v.route);
            assert(v.route.count);
            show(&v.route);
        }
        /* Fixture speed only. No control model runs in this test. */
        v.actual_kmh = t == 30 ? 0 : 1;
        Cell before = v.route.current;
        assert(route_step(&v) == 0);
        assert(separation(before, v.route.current) == (t && t % 5 == 0 && t != 30));
        if (!(t % 5))
            positions[t/5] = v.route.current;
        assert(gps_write(&v, out) == 0);
    }
    assert(platform_stop(&p) == 0);
    assert(same(positions[5], positions[6]) && !same(positions[14], (Cell){7,7}));
    rewind(out);
    char line[100], expected[100];
    assert(fgets(line, sizeof line, out) && !strcmp(line, "time,row,column,latitude,longitude\n"));
    for (int i = 0; i < 15; ++i) {
        Cell c = positions[i];
        snprintf(expected, sizeof expected, "%d,%d,%d,%.4f,%.4f\n", i*5, c.row, c.col,
                 12.9340 + 0.0005*c.row, 77.5340 + 0.0005*c.col);
        assert(fgets(line, sizeof line, out) && !strcmp(line, expected));
    }
    assert(!fgets(line, sizeof line, out) && feof(out));
    assert(fclose(out) == 0);
}

int main(int argc, char **argv)
{
    paths();
    movement();
    replay(argc == 2 ? argv[1] : NULL);
    puts("A* vs BFS, movement, CAN rerouting and 15 GPS observations passed");
    return 0;
}
