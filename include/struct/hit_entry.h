#ifndef GUARD_STRUCT_HIT_ENTRY_H
#define GUARD_STRUCT_HIT_ENTRY_H

#include "global.h"

/* A block on the map that can be hit from below. */
struct HitEntry
{
    u8 flags;       /* bit 0: stays solid after a hit, bit 1: already hit */
    u8 tileX;
    u8 tileY;
    u8 tileZ;       /* height in half tiles */
    u16 half4;      /* its "hit" flag is 0x1360 + half4 */
    u8 filler6[0x8 - 0x6];
    u8 *data;       /* [0]: drop kind, [6..7]: drop table index */
};

#endif // GUARD_STRUCT_HIT_ENTRY_H
