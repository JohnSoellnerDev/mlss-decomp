#ifndef GUARD_STRUCT_COMPANION_OBJ_H
#define GUARD_STRUCT_COMPANION_OBJ_H

#include "global.h"

/* CompanionObj.facing as bits */
struct CompanionObjFacingBits
{
    u8 dir : 3;
    u8 unused3 : 5;
} __attribute__((packed));

union CompanionObjFacingByte
{
    u8 byte;
    struct CompanionObjFacingBits bits;
} __attribute__((packed));

/* CompanionObj.flags1D6 as bits */
struct CompanionObjFlags1D6Bits
{
    u8 unused0 : 2;
    u8 bit2 : 1;
    u8 unused3 : 5;
} __attribute__((packed));

union CompanionObjFlags1D6Byte
{
    u8 byte;
    struct CompanionObjFlags1D6Bits bits;
} __attribute__((packed));

/* CompanionObj.flags20C as bits */
struct CompanionObjFlags20CBits
{
    u8 unused0 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

union CompanionObjFlags20CByte
{
    u8 byte;
    struct CompanionObjFlags20CBits bits;
} __attribute__((packed));

/* CompanionObj.flags20D as bits */
struct CompanionObjFlags20DBits
{
    u8 unused0 : 2;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 unused4 : 1;
    u8 bit5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union CompanionObjFlags20DByte
{
    u8 byte;
    struct CompanionObjFlags20DBits bits;
} __attribute__((packed));

/* CompanionObj.flags20E as bits */
struct CompanionObjFlags20EBits
{
    u8 unused0 : 2;
    u8 bit2 : 1;
    u8 unused3 : 5;
} __attribute__((packed));

union CompanionObjFlags20EByte
{
    u8 byte;
    struct CompanionObjFlags20EBits bits;
} __attribute__((packed));

/* CompanionObj.flags20F as bits */
struct CompanionObjFlags20FBits
{
    u8 unused0 : 2;
    u8 bit2 : 1;
    u8 unused3 : 5;
} __attribute__((packed));

union CompanionObjFlags20FByte
{
    u8 byte;
    struct CompanionObjFlags20FBits bits;
} __attribute__((packed));

/* CompanionObj.flags33D as bits */
struct CompanionObjFlags33DBits
{
    u8 unused0 : 3;
    u8 bit3 : 1;
    u8 unused4 : 4;
} __attribute__((packed));

union CompanionObjFlags33DByte
{
    u8 byte;
    struct CompanionObjFlags33DBits bits;
} __attribute__((packed));

/* CompanionObj.flags33E as bits */
struct CompanionObjFlags33EBits
{
    u8 unused0 : 4;
    u8 bit4 : 1;
    u8 unused5 : 3;
} __attribute__((packed));

union CompanionObjFlags33EByte
{
    u8 byte;
    struct CompanionObjFlags33EBits bits;
} __attribute__((packed));

/* CompanionObj.state as bits */
struct CompanionObjStateBits
{
    u8 low3 : 3;
    u8 unused3 : 5;
} __attribute__((packed));

union CompanionObjStateByte
{
    u8 byte;
    struct CompanionObjStateBits bits;
} __attribute__((packed));

struct CompanionObj
{
    u8 filler0[0x2 - 0x0];
    u8 angle;
    u8 filler3[0xC - 0x3];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    union CompanionObjFacingByte facing;
    u8 filler25[0x28 - 0x25];
    struct CompanionObj *entries[2];
    u8 filler30[0x100 - 0x30];
    s16 tbl[24];
    u8 filler130[0x198 - 0x130];
    u32 altHandler;
    u8 filler19C[0x1A0 - 0x19C];
    u32 handler;
    u32 handler1A4;
    u32 handler1A8;
    u32 nextHandler;
    u8 *animTable;
    struct Sensor *sensor;
    u8 filler1B8[0x1BE - 0x1B8];
    s16 variant;
    u8 filler1C0[0x1D0 - 0x1C0];
    u16 index1D0;
    u16 timer;
    u8 filler1D4[0x1D6 - 0x1D4];
    union CompanionObjFlags1D6Byte flags1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 homeX;
    s32 homeY;
    u8 filler1E4[0x208 - 0x1E4];
    u8 flags208;
    u8 filler209[0x20C - 0x209];
    union CompanionObjFlags20CByte flags20C;
    union CompanionObjFlags20DByte flags20D;
    union CompanionObjFlags20EByte flags20E;
    union CompanionObjFlags20FByte flags20F;
    u8 filler210[0x214 - 0x210];
    union CompanionObjStateByte state;
    u8 filler215;
    u8 flags216;
    u8 filler217[0x23E - 0x217];
    u16 speed23E;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x248 - 0x246];
    u32 stepLen;
    u8 filler24C[0x272 - 0x24C];
    u16 size272;
    u16 size274;
    u16 size276;
    u16 size278; /* sensor width: half of it either side of x (variant 0) */
    u16 size27A;
    u16 size27C; /* sensor height: how far above y it reaches (variant 1) */
    u8 filler27E[0x294 - 0x27E];
    struct Sprite *sprite;
    u8 filler298[0x2C8 - 0x298];
    u32 unk2C8;
    u8 filler2CC[0x2F8 - 0x2CC];
    u16 speed2F8;
    u8 filler2FA[0x338 - 0x2FA];
    u8 *methods;
    u8 filler33C;
    union CompanionObjFlags33DByte flags33D;
    union CompanionObjFlags33EByte flags33E;
    u8 filler33F[0x344 - 0x33F];
    struct CompanionObj *child;
    u8 filler348[0x352 - 0x348];
    u8 flags352;
    u8 filler353;
};

#endif // GUARD_STRUCT_COMPANION_OBJ_H
