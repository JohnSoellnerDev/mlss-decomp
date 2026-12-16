#ifndef GUARD_STRUCT_TILE_INFO_H
#define GUARD_STRUCT_TILE_INFO_H

#include "global.h"

/* An 8-byte gTileInfoTbl entry. */
struct TileInfo
{
    u8 ***names;
    u8 unk4;
    u8 filler5[0x8 - 0x5];
};

#endif // GUARD_STRUCT_TILE_INFO_H
