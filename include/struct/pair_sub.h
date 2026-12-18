#ifndef GUARD_STRUCT_PAIR_SUB_H
#define GUARD_STRUCT_PAIR_SUB_H

#include "global.h"
#include "structs.h"

struct PairSprite;

/* PairSub.type26: bits 0-1 flags, bits 4-5 the collision layers the object stands on */
struct PairSubType26Bits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
} __attribute__((packed));

union PairSubType26
{
    u8 byte;
    struct PairSubType26Bits bits;
} __attribute__((packed));

/* PairSub.flags35A as bits */
struct PairSubFlags35ABits
{
    u8 unused0 : 1;
    u8 b1 : 1;
    u8 unused2 : 6;
} __attribute__((packed));

union PairSubFlags35AByte
{
    u8 byte;
    struct PairSubFlags35ABits bits;
} __attribute__((packed));

/* PairSub.flags20F as bits */
struct PairSubFlags20FBits
{
    u8 unused0 : 2;
    u8 b2 : 1;
    u8 unused3 : 5;
} __attribute__((packed));

union PairSubFlags20FByte
{
    u8 byte;
    struct PairSubFlags20FBits bits;
} __attribute__((packed));

/* PairSub.flags210 as bits */
struct PairSubFlags210Bits
{
    u8 unused0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 unused3 : 5;
} __attribute__((packed));

union PairSubFlags210Byte
{
    u8 byte;
    struct PairSubFlags210Bits bits;
} __attribute__((packed));

struct PairSub
{
    u8 filler0;
    s8 unk01; /* entry it looks at, -1: none */
    u8 dir2; /* bits 5-7: facing */
    u8 filler3;
    u16 state4;
    u8 filler6[0xC - 0x6];
    s32 posX;
    s32 posY;
    s32 posZ; /* height (posZ, 8.8 fixed point) */
    s32 posZB; /* height above that (posZB: jump/offset) */
    u8 filler1C[0x24 - 0x1C];
    struct DirByte dir24; /* bits 0-2: facing (0-7) */
    u8 filler25;
    union PairSubType26 type26;
    u8 filler27[0x29 - 0x27];
    s8 unk29;
    u8 filler2A[0x34 - 0x2A];
    s32 unk34; /* saved X */
    s32 unk38; /* saved Y */
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4E - 0x44];
    u8 flags4E;
    u8 filler4F[0x54 - 0x4F];
    u8 byte54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 state20E;
    union PairSubFlags20FByte flags20F;
    union PairSubFlags210Byte flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 stateBits214;
    u8 filler215[0x217 - 0x215];
    u8 flags217;
    u8 filler218[0x230 - 0x218];
    u32 link230;
    u32 link234;
    u8 field238;
    u8 field239;
    u8 filler23A;
    u8 field23B;
    u8 filler23C[0x23E - 0x23C];
    u16 move23E;
    u16 move240;
    u16 ofsX242;
    u16 ofsY244;
    u8 filler246[0x24C - 0x246];
    s32 baseZ24C;
    s32 baseZB250;
    u8 filler254[0x258 - 0x254];
    s32 moveLeft258;
    s32 path25C;
    u16 move260;
    u8 filler262[0x274 - 0x262];
    u16 shadow274;
    u8 filler276[0x27A - 0x276];
    u16 shadow27A;
    u8 filler27C[0x294 - 0x27C];
    struct PairSpr *sprite;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 filler2B6[0x2DE - 0x2B6];
    u16 frames2DE;
    u8 filler2E0[0x338 - 0x2E0];
    u8 *routines;
    u8 slot33C;
    u8 filler33D;
    s8 entryIndex33E;
    u8 filler33F[0x351 - 0x33F];
    u8 flags351;
    u8 mode352;
    u8 flags353;
    u8 field354;
    u8 field355;
    u8 filler356[0x358 - 0x356];
    u8 flags358;
    u8 filler359;
    union PairSubFlags35AByte flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    u8 *frames;
    struct PairSprite *attached36C; /* a sprite drawn with the part */
    u8 filler370[0x388 - 0x370];
    struct PairSub *partner;
};

#endif // GUARD_STRUCT_PAIR_SUB_H
