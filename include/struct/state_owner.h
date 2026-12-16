#ifndef GUARD_STRUCT_STATE_OWNER_H
#define GUARD_STRUCT_STATE_OWNER_H

#include "global.h"

struct StateOwner
{
    u8 filler0[0x4 - 0x0];
    u32 callback;
    u8 filler8[0x10 - 0x8];
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 index;
    s16 unk18;
    u8 filler1A[0x1C - 0x1A];
};

#endif // GUARD_STRUCT_STATE_OWNER_H
