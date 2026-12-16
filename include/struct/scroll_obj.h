#ifndef GUARD_STRUCT_SCROLL_OBJ_H
#define GUARD_STRUCT_SCROLL_OBJ_H

#include "global.h"

/* The map object's scroll state for its 3 BG layers (index 2 is the main layer). */
struct ScrollObj
{
    u8 filler0[0x10 - 0x0];
    u16 posX;
    u16 speedX;
    u16 speedY;
    u8 filler16[0x18 - 0x16];
    u16 posY;
    u8 filler1A[0x22 - 0x1A];
    u16 targetX;
    u16 targetY;
    u8 filler26[0x36 - 0x26];
    u16 width[3];
    u16 height[3];
    u8 filler42[0x4E - 0x42];
    s16 camX[3];
    s16 camY[3];
    s16 scrollX[3];
    s16 scrollY[3];
    s16 unk66[3];
    s16 unk6C[3];
    u16 baseX[3];
    u16 baseY[3];
    s16 rateX[3];
    s16 rateY[3];
    u8 flags[3];
    u8 filler8D[0x579 - 0x8D];
    u8 bgDirty;
};

#endif // GUARD_STRUCT_SCROLL_OBJ_H
