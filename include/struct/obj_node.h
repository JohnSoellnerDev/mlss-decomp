#ifndef GUARD_STRUCT_OBJ_NODE_H
#define GUARD_STRUCT_OBJ_NODE_H

#include "global.h"

struct ObjNode
{
    u32 unk00;
    u32 unk04;
    u32 unk08;
    s16 unk0C;
    u16 unk0E;
    u8 unk10;
    u8 unk11;
    u8 flags;
    u8 flags13;
    u16 slotMask;
    u16 unk16;
    u16 unk18;
    u16 unk1A;
    u16 unk1C;
    u8 unk1E;
    u8 filler1F[0x22 - 0x1F];
    u8 unk22;
    u8 filler23[0x29 - 0x23];
    u8 flags29;
    u8 filler2A[0x2E - 0x2A];
    u16 rangeStart;
    u16 rangeLen;
    u8 filler32[0x38 - 0x32];
    void *unk38;
    u8 filler3C[0x44 - 0x3C];
    u32 block44;
    u32 block48;
    u32 block4C;
    u32 block50;
    s32 unk54;
    s32 unk58;
    u8 filler5C[0x64 - 0x5C];
    struct ObjNode *prev;
    struct ObjNode *next;
};

#endif // GUARD_STRUCT_OBJ_NODE_H
