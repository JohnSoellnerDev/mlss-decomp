#ifndef GUARD_STRUCT_SUB_OBJ_H
#define GUARD_STRUCT_SUB_OBJ_H

#include "global.h"

struct SubObj
{
    u16 unk00;
    u16 unk02;
    u16 unk04;
    u16 unk06;
    u8 filler8[0xC - 0x8];
    u16 unkC;
    u16 unkE;
    u8 filler10;
    u8 unk11;
    u8 unk12;
    u8 filler13;
    void *owner14;
    s32 h;
    u8 filler1C[0x1F - 0x1C];
    u8 unk1F;
    u8 filler20;
    u8 unk21;
    u8 filler22[0x24 - 0x22];
    u8 dir : 3;
    u8 rest24 : 5;
    u8 filler25[0x368 - 0x25];
    u8 *table;
};

#endif // GUARD_STRUCT_SUB_OBJ_H
