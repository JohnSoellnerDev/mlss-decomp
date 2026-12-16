#ifndef GUARD_STRUCT_PARTNER_H
#define GUARD_STRUCT_PARTNER_H

#include "global.h"

struct Partner
{
    u8 filler0[0x4 - 0x0];
    s16 unk4;
    u8 filler6[0xC - 0x6];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
    u8 filler1C[0x7E - 0x1C];
    u8 flags7E;
    u8 filler7F[0xF5 - 0x7F];
    s8 unkF5;
    u8 fillerF6[0x106 - 0xF6];
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x20C - 0x10A];
    u8 unk20C;
    u8 filler20D[0x242 - 0x20D];
    s16 vx; /* x speed per frame */
    s16 vy; /* y speed per frame */
    u8 filler246[0x278 - 0x246];
    u16 width; /* 8.8 fixed point */
    u8 filler27A[0x27C - 0x27A];
    u16 height; /* 8.8 fixed point */
    u8 filler27E[0x280 - 0x27E];
};

#endif // GUARD_STRUCT_PARTNER_H
