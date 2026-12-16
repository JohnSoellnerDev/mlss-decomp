#ifndef GUARD_STRUCT_SLOT_STATE_H
#define GUARD_STRUCT_SLOT_STATE_H

#include "global.h"

struct SlotState
{
    u8 unk0;
    u8 unk1;
    u8 filler2[0x4 - 0x2];
    u8 *unk4;
    u8 filler8[0x10 - 0x8];
    u8 unk10[2];
    u8 unk12;
    s8 unk13;
};

#endif // GUARD_STRUCT_SLOT_STATE_H
