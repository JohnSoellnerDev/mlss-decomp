#ifndef GUARD_STRUCT_COMPANION_OBJ_H
#define GUARD_STRUCT_COMPANION_OBJ_H

#include "global.h"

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
    u8 facing;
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
    u8 flags1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 homeX;
    s32 homeY;
    u8 filler1E4[0x208 - 0x1E4];
    u8 flags208;
    u8 filler209[0x20C - 0x209];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u8 state;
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
    u8 flags33D;
    u8 flags33E;
    u8 filler33F[0x344 - 0x33F];
    struct CompanionObj *child;
    u8 filler348[0x352 - 0x348];
    u8 flags352;
    u8 filler353;
};

#endif // GUARD_STRUCT_COMPANION_OBJ_H
