#ifndef GUARD_STRUCT_E0_E0_CHAR_H
#define GUARD_STRUCT_E0_E0_CHAR_H

#include "global.h"

struct E0E0Char
{
    u8 filler0[0x4 - 0x0];
    s32 unk04;
    s32 unk08;
    u8 fillerC[0x24 - 0xC];
    u8 unk24;
    u8 filler25[0x30 - 0x25];
    struct E0E0Table *unk30;
    struct SubObj *unk34;
    u16 unk38;
    u8 filler3A[0x3C - 0x3A];
};

#endif // GUARD_STRUCT_E0_E0_CHAR_H
