#ifndef GUARD_MARIO_BROS_EFFECT_H
#define GUARD_MARIO_BROS_EFFECT_H

#include "global.h"

/* A cloud of dust, a splash, points that rise (gMb.effects) */
struct MbEffect
{
    /* 00 */ u16 kind; /* 0: free */
    /* 02 */ u8 phase;
    /* 04 */ u16 tile;
    /* 06 */ u8 unk6;
    /* 07 */ u8 flags7;
    /* 08 */ u8 frame;
    /* 09 */ u8 unk9;
    /* 0C */ s32 x; /* 24.8 */
    /* 10 */ s32 y;
    /* 14 */ s32 vx;
    /* 18 */ s32 vy;
    /* 1C */ u16 timer;
    /* 20 */ void *work;
};

#endif /* GUARD_MARIO_BROS_EFFECT_H */
