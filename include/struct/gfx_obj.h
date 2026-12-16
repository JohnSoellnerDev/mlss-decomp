#ifndef GUARD_STRUCT_GFX_OBJ_H
#define GUARD_STRUCT_GFX_OBJ_H

#include "global.h"

struct GfxObj
{
    u8 filler0[0x4 - 0x0];
    s16 h04;
    s16 h06;
    s16 h08;
    s16 h0A;
    u16 h0C;
    u8 fillerE[0x10 - 0xE];
    u8 b10;
    u8 b11;
    u8 b12;
    u8 b13;
    u16 h14;
    u8 filler16[0x18 - 0x16];
    void *handler;
    u8 unk1C;
    u8 filler1D;
    u16 unk1E;
    u16 unk20;
    u8 b22;
    u8 filler23;
    u32 unk24;
    u32 unk28;
    void *data2C;
    u16 h30;
    u8 filler32[0x34 - 0x32];
    u32 w34;
    u8 filler38[0x5C - 0x38];
};

#endif // GUARD_STRUCT_GFX_OBJ_H
