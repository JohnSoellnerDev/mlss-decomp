#ifndef GUARD_STRUCT_HIT_ENTRY_H
#define GUARD_STRUCT_HIT_ENTRY_H

#include "global.h"

struct HitEntry
{
    u8 flags;
    u8 tileX;
    u8 tileY;
    u8 tag;
    u16 half4;
    u8 filler6[0x8 - 0x6];
    u8 *data;
};

#endif // GUARD_STRUCT_HIT_ENTRY_H
