/* Export the original planner's grid and paths for each recorded PLAN event. */
#include "platform.h"

int main(void)
{
    Route route = {0};
    char line[512];
    unsigned t, row, col;
    while (fgets(line, sizeof line, stdin)) {
        if (sscanf(line, "%u CLOSE cell=(%u,%u)", &t, &row, &col) == 3) {
            if (row >= GRID_SIZE || col >= GRID_SIZE)
                return 1;
            route.blocked[row][col] = true;
        }
        if (sscanf(line, "%u PLAN from=(%u,%u)", &t, &row, &col) != 3)
            continue;
        if (row >= GRID_SIZE || col >= GRID_SIZE)
            return 1;
        route.current = (Cell){row, col};
        if (route_plan(&route) < 0)
            return 1;
        printf("%u MAP ", t);
        for (int i = 0; i < GRID_SIZE * GRID_SIZE; ++i)
            putchar(route.blocked[i / GRID_SIZE][i % GRID_SIZE] ? '#' : '.');
        for (unsigned i = 0; i < route.count; ++i)
            printf(" %u", (unsigned)(route.path[i].row * GRID_SIZE + route.path[i].col));
        putchar('\n');
    }
    return ferror(stdin) || fflush(stdout) == EOF;
}
