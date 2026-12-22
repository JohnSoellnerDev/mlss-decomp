/* Picks one of the text printer's fonts. */

#include "global.h"
#include "system/driver_params.h"
#include "globals.h"

/* Returns font `index` of the text printer: its glyph sets. */
u32 **table_085213b8(u32 index)
{
    return gDriverParams[index];
}
