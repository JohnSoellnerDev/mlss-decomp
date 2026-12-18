#ifndef GUARD_STRUCT_SLOT_BUF_H
#define GUARD_STRUCT_SLOT_BUF_H

#include "global.h"

struct SlotBuf
{
    u8 value;
    u8 prev;
    u8 filler2[0x10 - 0x2];
    u8 pair[2];
    u8 unk12;
    s8 unk13;
    u8 filler14[0x16 - 0x14];
    u8 unk16;
};

#endif // GUARD_STRUCT_SLOT_BUF_H
