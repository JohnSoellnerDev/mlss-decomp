#ifndef GUARD_STRUCT_HIT_ENTRY_H
#define GUARD_STRUCT_HIT_ENTRY_H

#include "global.h"

/* A block on the map that can be hit from below. */
struct HitEntry
{
    u8 solid : 1; /* stays solid after a hit */
    u8 hit : 1; /* its story flag is set */
    u8 unk0_2 : 6;
    u8 tileX;
    u8 tileY;
    u8 tileZ;       /* height in half tiles */
    u16 half4;      /* its "hit" flag is 0x1360 + half4 */
    u8 filler6[0x8 - 0x6];
    u8 *data;       /* [0]: drop kind, [6..7]: drop table index */
};

#endif // GUARD_STRUCT_HIT_ENTRY_H
