#ifndef GUARD_STRUCT_EFFECT_OBJ_H
#define GUARD_STRUCT_EFFECT_OBJ_H

#include "global.h"

struct EffectObj
{
    u32 unk00;
    s32 unk04;
    s32 unk08;
    void *unk0C;
    s32 unk10;
    s32 unk14; /* position X, 8.8 fixed point */
    s32 unk18; /* position Y */
    s32 unk1C; /* previous position X (saved by obj_effect_child_method) */
    s32 unk20; /* previous position Y */
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    u32 unk34;
    u32 unk38;
    u32 unk3C;
    u32 unk40;
    s32 unk44;
    u8 filler48[0x4C - 0x48];
    u32 unk4C;
    u32 unk50;
    u32 unk54;
    u32 unk58;
    u8 filler5C[0x68 - 0x5C];
    u16 unk68;
    u8 filler6A[0x6C - 0x6A];
    u32 unk6C;
    u32 unk70;
    u32 unk74;
    u32 unk78;
    u32 unk7C;
    u8 filler80[0x88 - 0x80];
    u32 unk88;
};

#endif // GUARD_STRUCT_EFFECT_OBJ_H
