#ifndef SENTINELEV_GPS_H
#define SENTINELEV_GPS_H

#include "vehicle.h"

/* Integer ten-thousandths keep the decimal separator independent of locale. */
static inline unsigned latitude_units(Cell c) { return 129340u + 5u * c.row; }
static inline unsigned longitude_units(Cell c) { return 775340u + 5u * c.col; }

#endif
