#ifndef GUARD_STRUCT_ENEMY_REC_H
#define GUARD_STRUCT_ENEMY_REC_H

#include "global.h"

struct EnemyRec
{
    u8 filler0;
    u8 unk1;
    u8 filler2[0x1A - 0x2];
    u16 waitTimer;
    u8 filler1C[0x1E - 0x1C];
    u8 frames[4];
    u8 bobAmp; /* amplitude of the hover bob (times sin / 64) */
    u8 filler23;
    u16 hoverHeight; /* hover height above the ground, in 16 px units */
    u16 hoverSpeed; /* how fast the hover height is approached, per frame */
    u8 aimFrame[4]; /* sprite frame while aiming, per variant */
    u8 aimTime[4]; /* frames spent aiming before the leap, per variant */
    u16 leapSpeed[4]; /* speed of the leap at the hero, per variant */
};

#endif // GUARD_STRUCT_ENEMY_REC_H
