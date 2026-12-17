/* Returns the index of the driver parameter table gDriverParams, which the font code reads. */

#include "global.h"
#include "system/driver_params.h"

extern u32 gDriverParams[];

/* Returns word number index of the driver parameter table gDriverParams (the font code takes its font lists from entries 1 and 3). */
u32 table_085213b8(u32 index)
{
    return gDriverParams[index];
}
