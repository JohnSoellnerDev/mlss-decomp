#ifndef GUARD_STRUCT_SLOT_CHILD_H
#define GUARD_STRUCT_SLOT_CHILD_H

#include "global.h"

struct SlotChild
{
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u8 filler8[0x10 - 0x8];
    u8 *sprite;
    u8 filler14[0x18 - 0x14];
    u32 unk18;
    u8 filler1C[0x1F - 0x1C];
    u8 unk1F;
    u32 unk20;
};

#endif // GUARD_STRUCT_SLOT_CHILD_H
