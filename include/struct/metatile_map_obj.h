#ifndef GUARD_STRUCT_METATILE_MAP_OBJ_H
#define GUARD_STRUCT_METATILE_MAP_OBJ_H

#include "global.h"
#include "struct/task.h"

/* The map object's metatile layers (as struct MetatileMapObj in scene/scene_overlay.c). */
struct MetatileMapObj
{
    struct Task task;
    u8 filler1C[0x1E - 0x1C];
    u16 selector;
    u8 filler20[0x26 - 0x20];
    u16 lastMapCols; /* mapCols of the last layer load_layer_columns loaded */
    u16 lastMapRows;
    u16 layerCols[3]; /* metatiles per map row of each layer (mapCols rounded up to 4) */
    u16 rows[3]; /* mapRows, cut to 8 bits */
    u16 pixelW[3]; /* mapCols * 16 */
    u16 pixelH[3]; /* mapRows * 16 */
    u16 mapCols[3]; /* map width in metatiles */
    u16 mapRows[3]; /* map height in metatiles */
    u8 filler4E[0x94 - 0x4E];
    u16 *bgBuf;
    u16 *tilemap;
    u8 filler9C[0xA8 - 0x9C];
    u16 (*metatiles)[4];
    u8 fillerAC[0x579 - 0xAC];
    u8 bgDirty;
    u8 filler57A[0x57C - 0x57A];
};

#endif // GUARD_STRUCT_METATILE_MAP_OBJ_H
