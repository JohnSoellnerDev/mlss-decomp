#ifndef GUARD_STRUCT_SUB_OBJ_A_H
#define GUARD_STRUCT_SUB_OBJ_A_H

#include "global.h"

/* One of the pair's two units (SceneObj.subA / subB). */
struct SubObjA
{
    u8 filler0[0x4 - 0x0];
    s16 unk4;
    u8 filler6[0xC - 0x6];
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x34 - 0x1C];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54; /* 0 for the first of the pair */
    u8 filler55[0x20D - 0x55];
    u8 flags20D;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 flags214;
    u8 filler215[0x23B - 0x215];
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 half23E;
    u16 half240;
    u8 filler242[0x260 - 0x242];
    u16 half260;
    u8 filler262[0x294 - 0x262];
    struct SubSprite *sprite;
    u8 filler298[0x351 - 0x298];
    u8 flags351;
    u8 flags352;
    u8 filler353[0x358 - 0x353];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SubAnim *anim368;
    void *aux36C;
};

#endif // GUARD_STRUCT_SUB_OBJ_A_H
