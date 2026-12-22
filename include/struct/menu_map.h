#ifndef GUARD_STRUCT_MENU_MAP_H
#define GUARD_STRUCT_MENU_MAP_H

#include "global.h"
#include "struct/map_anim_slot.h"
#include "struct/task.h"

/* The map behind a menu screen: loaded like struct FieldMap, but it doesn't scroll, and it has 16 tile
 * animation slots for each of two maps. */
struct MenuMap
{
    struct Task task;
    s16 phase; /* loading phase, -5 to 0 (map_obj_loader_step) */
    u16 selector; /* the map's row in gColumnTable */
    u8 filler20[0x22 - 0x20];
    u16 startX;
    u16 startY;
    u16 gridCols; /* size of the last layer loaded */
    u16 gridRows;
    u16 stride[3]; /* metatiles per row of each layer (mapCols rounded up to 4) */
    u16 rows[3]; /* mapRows, cut to 8 bits */
    u16 pixelW[3];
    u16 pixelH[3];
    u16 mapCols[3]; /* size in metatiles */
    u16 mapRows[3];
    u8 filler4E[0x94 - 0x4E];
    u16 *bgBuf; /* tilemap of BG1-BG3 */
    u16 *tilemap; /* 0x800 metatile numbers a layer */
    u8 filler9C[0xA4 - 0x9C];
    void *tileBuf;
    u16 (*metatiles)[4];
    struct MapAnimSlot anim[32];
    u8 fillerA2C[0xA39 - 0xA2C];
    u8 bgDirty;
    u8 fillerA3A[0xA3C - 0xA3A];
    void *menu;
    u8 fillerA40[0xA5A - 0xA40];
    u8 emptyLayer; /* the last layer without a layout */
    u8 fillerA5B;
};

#endif // GUARD_STRUCT_MENU_MAP_H
