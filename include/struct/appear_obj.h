#ifndef GUARD_STRUCT_APPEAR_OBJ_H
#define GUARD_STRUCT_APPEAR_OBJ_H

#include "global.h"

struct AppearObj
{
    u8 filler0[0x8 - 0x0];
    struct PartObj *unk08;
    u8 fillerC[0x10 - 0xC];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    void *unk28;
    void *unk2C;
    u8 filler30[0x38 - 0x30];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    void (*unk4C)(struct AppearObj *);
    u8 filler50[0x79 - 0x50];
    u8 unk79;
    u16 unk7A;
    u16 unk7C;
    s16 unk7E;
    u32 unk80;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x92 - 0x90];
    u16 unk92;
    s32 unk94;
    s32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 unkAC;
    u16 unkAE;
};

#endif // GUARD_STRUCT_APPEAR_OBJ_H
