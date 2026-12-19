#include "platform.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>

enum { SIDE = GRID_SIZE, CELLS = SIDE * SIDE, GOAL = CELLS - 1 };

static const char map[SIDE][SIDE + 1] = {
    "........",
    ".####...",
    "....#...",
    "..#.#.#.",
    "..#...#.",
    "..####..",
    "......#.",
    "...#...."
};

static bool valid(Cell c)
{
    return c.row < SIDE && c.col < SIDE;
}

static int invalid(void)
{
    errno = EINVAL;
    return -1;
}

static int distance(Cell a, Cell b)
{
    return abs(a.row - b.row) + abs(a.col - b.col);
}

static Cell cell(int index)
{
    return (Cell){index / SIDE, index % SIDE};
}

typedef struct {
    int cost, parent, order;
    bool closed;
} Node;

/* A linear scan keeps the frontier bounded to one entry per grid cell. */
static int best_open(const Node nodes[CELLS])
{
    int best = -1, best_score = 0;
    for (int i = 0; i < CELLS; ++i) {
        if (nodes[i].closed || nodes[i].cost == CELLS)
            continue;
        int score = nodes[i].cost + distance(cell(i), cell(GOAL));
        if (best < 0 || score < best_score ||
            (score == best_score && nodes[i].order < nodes[best].order)) {
            best = i;
            best_score = score;
        }
    }
    return best;
}

int route_plan(Route *route)
{
    if (!route || !valid(route->current))
        return invalid();

    route->count = route->next = 0;
    route->dirty = false;
    /* Merge the base map without losing closures delivered before this plan. */
    for (int r = 0; r < SIDE; ++r)
        for (int c = 0; c < SIDE; ++c)
            if (map[r][c] == '#')
                route->blocked[r][c] = true;

    Cell start = route->current;
    if (route->blocked[start.row][start.col] || route->blocked[SIDE-1][SIDE-1])
        return 1;

    Node nodes[CELLS];
    for (int i = 0; i < CELLS; ++i)
        nodes[i] = (Node){.cost = CELLS};
    nodes[start.row * SIDE + start.col] = (Node){.parent = -1};
    int order = 0;
    static const int moves[][2] = {{0,1}, {1,0}, {0,-1}, {-1,0}};
    for (;;) {
        int current = best_open(nodes);
        if (current < 0)
            return 1;
        if (current == GOAL) {
            route->count = nodes[current].cost + 1;
            for (int i = route->count - 1; i >= 0; --i) {
                route->path[i] = cell(current);
                current = nodes[current].parent;
            }
            route->next = 1;
            return 0;
        }
        nodes[current].closed = true;
        Cell here = cell(current);
        for (int k = 0; k < 4; ++k) {
            int r = here.row + moves[k][0], c = here.col + moves[k][1];
            if (r < 0 || r >= SIDE || c < 0 || c >= SIDE || route->blocked[r][c])
                continue;
            Node *next = &nodes[r * SIDE + c];
            int cost = nodes[current].cost + 1;
            if (!next->closed && cost < next->cost)
                *next = (Node){.cost = cost, .parent = current, .order = ++order};
        }
    }
}

int route_step(Vehicle *v)
{
    if (!v || !valid(v->route.current) || !isfinite(v->actual_kmh))
        return invalid();
    Route *route = &v->route;
    if (!v->tick || v->tick > LAST_TICK || v->tick % 5 || v->actual_kmh <= 0 ||
        route->dirty || !route->count || !distance(route->current, cell(GOAL)))
        return 0;
    if (route->count > CELLS || !route->next || route->next >= route->count)
        return invalid();

    Cell next = route->path[route->next];
    if (!valid(next) || distance(route->current, next) != 1 ||
        route->blocked[next.row][next.col] || map[next.row][next.col] == '#')
        return invalid();
    route->current = next;
    ++route->next;
    return 0;
}
