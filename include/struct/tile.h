#ifndef GUARD_STRUCT_TILE_H
#define GUARD_STRUCT_TILE_H

#include "global.h"

/* one map cell as tile_query and tile_ptr_at return it */
struct Tile
{
    u8 kindA : 3;
    u16 shape : 4;
    u8 unk7 : 1;
    u8 unk8;
    u8 kindC : 4;
    u8 unk20 : 4;
    u8 unk24 : 5;
    u8 mode : 2; /* read as a 32-bit field, so no 16-bit zero extension is generated */
    u8 unk31 : 1;
};

#endif // GUARD_STRUCT_TILE_H
