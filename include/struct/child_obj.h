#ifndef GUARD_STRUCT_CHILD_OBJ_H
#define GUARD_STRUCT_CHILD_OBJ_H

#include "global.h"

/* A child object of the field scripts, and the objects of the stack minigame (the stack, its pairs,
   parts and puffs) built the same way: a class pointer, its sprite and its parts. */
struct ChildObj
{
    s32 kind;
    u8 filler4[0x8 - 0x4];
    struct ChildObj *next;
    struct ObjVtable *vtable;
    u8 *sprite; /* its sprite, or the window of the stack minigame's text object */
    u8 filler14[0x18 - 0x14];
    s32 unk18;                  /* stack: x (8.8 fixed point) */
    s32 unk1C;                  /* stack: y, bounces between 0x4000 and 0x8000 */
    u8 filler20[0x2C - 0x20];
    s32 unk2C;
    struct ChildTable *table;   /* the stack minigame keeps a part here */
    struct ChildPart *part34;
    struct PlacedObj *placed38;
    u8 filler3C[0x48 - 0x3C];
    struct ChildPart *part48;
    u8 filler4C[0x60 - 0x4C];
    s32 unk60;
    s32 unk64;
    u8 filler68[0x6C - 0x68];
    struct ChildPart *part6C;   /* stack: upper part (frame 3) */
    struct ChildPart *part70;   /* stack: lower part (frame 4) */
    struct ChildPart *part74;   /* stack: side part (frame 9, or 0xC when mirrored) */
    s32 unk78;                  /* stack: 1 idle, 2 spreading apart, 3 closing */
    s32 unk7C;
    s32 unk80;                  /* stack: y step per frame */
    s32 unk84;                  /* stack: how far the upper part sits above y */
    s32 unk88;                  /* stack: how far the lower part sits below y */
    s32 unk8C;                  /* stack: side part wobble phase, 0 = still */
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
