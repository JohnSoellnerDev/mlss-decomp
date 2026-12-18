#ifndef GUARD_STRUCT_WORLD_PART_H
#define GUARD_STRUCT_WORLD_PART_H

#include "global.h"

/* One of the eight objects of the world (gWorld->parts). */
struct WorldPart
{
    u8 filler0[0x10 - 0x0];
    struct WorldPartGfx *gfx;
    u8 filler14[0x18 - 0x14];
    s32 x; /* the actor's position (24.8) */
    s32 y;
    s32 z;
    u8 filler24[0x40 - 0x24];
    s32 x40;
    s32 y44;
    s32 z48;
    u8 filler4C[0xD8 - 0x4C];
    s32 homeX; /* where world_begin_scene puts it back */
    s32 homeY;
    s32 homeZ;
    u8 fillerE4[0xF6 - 0xE4];
    s16 unkF6; /* nonzero: put back at home by world_begin_scene */
    u8 fillerF8[0xFC - 0xF8];
    s16 unkFC;
    u8 fillerFE[0x10E - 0xFE];
    u16 unk10E;
};

#endif // GUARD_STRUCT_WORLD_PART_H
