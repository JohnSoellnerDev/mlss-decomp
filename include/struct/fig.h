#ifndef GUARD_STRUCT_FIG_H
#define GUARD_STRUCT_FIG_H

#include "global.h"

struct Fig
{
    u8 filler0[0x10 - 0x0];
    struct SpriteRef *sprite10;
    u8 filler14[0x28 - 0x14];
    struct Fig *part;
    u8 filler2C[0x34 - 0x2C];
    u8 *target34;
    s32 unk38;
    s32 unk3C;
    s32 x40;
    s32 y44;
    s32 z48;
    u8 filler4C[0x74 - 0x4C];
    const u8 *row74;
    u8 filler78[0x7E - 0x78];
    u8 unk7E;
    u8 flags7F;
    u8 filler80[0xD8 - 0x80];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    struct FigBody *body;
    u8 fillerE8[0xEC - 0xE8];
    s16 unkEC; /* ~heroEC: the bro's record in gParty */
    u8 fillerEE[0xF0 - 0xEE];
    u32 *tableF0;
    u8 slotF4;
    u8 fillerF5;
    s16 unkF6;
    s16 hpMaxF8;
    s16 unkFA;
    s16 unkFC; /* points left to spend on bros attacks */
    s16 spMaxFE;
    s16 unk100;
    u8 filler102[0x110 - 0x102];
    u8 flags110;
    u8 filler111[0x11E - 0x111];
    u16 h11E;
    u32 status120;
    u8 filler124[0x12C - 0x124];
    u8 status12C;
    u8 filler12D[0x130 - 0x12D];
};

#endif // GUARD_STRUCT_FIG_H
