#ifndef GUARD_STRUCT_MOTION_SLOT_H
#define GUARD_STRUCT_MOTION_SLOT_H

#include "global.h"

/* One of the four slots at gEffectState + 0x2A0 that move a point toward a target
 * (positions in 1/0x100 pixels). Slot i runs while bit i of gEffectState[0x55B]
 * bits 1-4 is set. */
struct MotionSlot
{
    s32 x;
    s32 y;
    s32 xBase; /* x rounded down to a whole pixel, at most 0xFF behind it */
    s32 yBase;
    s16 xLim; /* target, in pixels */
    s16 yLim;
    s32 vx;
    s32 vy;
    u8 unk1C;
    u8 filler1D[0x20 - 0x1D];
};

#endif // GUARD_STRUCT_MOTION_SLOT_H
