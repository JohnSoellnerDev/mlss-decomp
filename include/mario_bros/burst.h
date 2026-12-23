#ifndef GUARD_MARIO_BROS_BURST_H
#define GUARD_MARIO_BROS_BURST_H

#include "global.h"
#include "mario_bros/effect.h"

/* The way of a star: 24.8 in a frame */
struct MbVelocity
{
    s32 x;
    s32 y;
};

extern const struct MbVelocity gBurstVelocity[BURST_STARS]
                                             [4]; /* four speeds in the direction of every star */
extern const u16 gBurstFlashTiles[3];
extern MbEffectFn *const gBurstHandlers[2]; /* MbEffect.phase */

void mb_burst_spawn(s32 x, s32 y, s32 otherX, s32 otherY);
void mb_burst_flash(struct MbEffect *effect);
void mb_burst_draw_star(s32 x, s32 y);
void mb_burst_fly(struct MbEffect *effect);
void mb_burst_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_BURST_H */
