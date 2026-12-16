#ifndef GUARD_STRUCT_SAVE_ENTRY_H
#define GUARD_STRUCT_SAVE_ENTRY_H

#include "global.h"

struct SaveEntry
{
    u8 filler0[0x12 - 0x0];
    u16 unk12;
    u8 filler14[0x17 - 0x14];
    u8 unk17;
    u8 filler18[0x1C - 0x18];
};

#endif // GUARD_STRUCT_SAVE_ENTRY_H
