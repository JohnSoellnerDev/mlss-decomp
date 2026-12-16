#ifndef GUARD_STRUCT_CHILD_OBJ_H
#define GUARD_STRUCT_CHILD_OBJ_H

#include "global.h"

struct ChildObj
{
    s32 kind;
    u8 filler4[0x8 - 0x4];
    struct ChildObj *next;
    struct ObjVtable *vtable;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 filler13[0x18 - 0x13];
    s32 unk18;
    s32 unk1C;
    u8 filler20[0x2C - 0x20];
    s32 unk2C;
    struct ChildTable *table;
    struct ChildPart *part34;
    struct PlacedObj *placed38;
    u8 filler3C[0x48 - 0x3C];
    struct ChildPart *part48;
    u8 filler4C[0x60 - 0x4C];
    s32 unk60;
    s32 unk64;
    u8 filler68[0x6C - 0x68];
    struct ChildPart *part6C;
    struct ChildPart *part70;
    struct ChildPart *part74;
    s32 unk78;
    s32 unk7C;
    s32 unk80;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x20C - 0x90];
    u8 activeFlags; /* bit 0: the child is active, its update runs */
    u8 filler20D[0x22C - 0x20D];
    u32 unk22C_0 : 10;
    u32 unk22C_10 : 12;
    u32 unk22C_22 : 10;
    u8 filler230[0x338 - 0x230];
    struct ObjVtable *unk338;
    u8 filler33C[0x33E - 0x33C];
    u8 flags;
    u8 filler33F[0x344 - 0x33F];
    struct ChildObj *child;
};

#endif // GUARD_STRUCT_CHILD_OBJ_H
