#ifndef GUARD_STRUCT_CHAR_OBJ_H
#define GUARD_STRUCT_CHAR_OBJ_H

#include "global.h"

struct CharObj
{
    u8 filler0[0x4 - 0x0];
    s32 x;
    s32 y;
    u8 fillerC[0x14 - 0xC];
    u16 unk14;
    u8 filler16[0x24 - 0x16];
    u8 unk24;
    u8 filler25[0x30 - 0x25];
    struct ChildTable *table;
    u8 filler34[0x36 - 0x34];
    u16 flags; /* CHAR_FLAG_* */
    u8 filler38[0x44 - 0x38];
    s32 unk44;
};

#endif // GUARD_STRUCT_CHAR_OBJ_H
