#ifndef GUARD_MARIO_BROS_POINTS_EFFECT_H
#define GUARD_MARIO_BROS_POINTS_EFFECT_H

#include "global.h"
#include "mario_bros/effect.h"

extern const u16 gPointsTiles[10];           /* enum MbPoints */
extern const u8 gPointsFrames[10];           /* how long they stay */
extern MbEffectFn *const gPointsHandlers[2]; /* MbEffect.phase */

void mb_points_start(struct MbEffect *effect);
void mb_points_rise(struct MbEffect *effect);
void mb_points_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_POINTS_EFFECT_H */
