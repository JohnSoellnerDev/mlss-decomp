#ifndef GUARD_GFX_GFX_INLINE_H
#define GUARD_GFX_GFX_INLINE_H

#include "global.h"

extern const u8 gShapeTaskClass[];

/* Turns the point (*pa, *pb) by the 256-step angle a (nothing to do for 0). The table values are
   used at 1/64 and the products divided by 256. */
static inline void wipe_rotate(s32 *pa, s32 *pb, u8 a)
{
    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - *pb * (gSineTable[a] / 64)) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + a0 * (gSineTable[a] / 64)) / 256;
    }
}

#endif // GUARD_GFX_GFX_INLINE_H
