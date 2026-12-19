#include "platform.h"
#include "gps.h"

#include <errno.h>
#include <inttypes.h>

int gps_write(const Vehicle *v, FILE *out)
{
    if (!v || !out || v->route.current.row >= GRID_SIZE || v->route.current.col >= GRID_SIZE) {
        errno = EINVAL;
        return -1;
    }
    if (v->tick > LAST_TICK || v->tick % 5)
        return 0;
    if (!v->tick && fputs("time,row,column,latitude,longitude\n", out) == EOF)
        return -1;

    /* Integer ten-thousandths keep CSV decimals independent of locale. */
    unsigned row = v->route.current.row, col = v->route.current.col;
    unsigned lat = latitude_units(v->route.current), lon = longitude_units(v->route.current);
    if (fprintf(out, "%" PRIu32 ",%u,%u,%u.%04u,%u.%04u\n", v->tick, row, col,
                lat / 10000, lat % 10000, lon / 10000, lon % 10000) < 0)
        return -1;
    return fflush(out) == EOF ? -1 : 0;
}
