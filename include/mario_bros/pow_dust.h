#ifndef GUARD_MARIO_BROS_POW_DUST_H
#define GUARD_MARIO_BROS_POW_DUST_H

#include "global.h"
#include "mario_bros/effect.h"
#include "mario_bros/sprite.h"

#define POW_DUST_PICTURES 3

extern const struct MbOam *const gPowDustSprites[POW_DUST_PICTURES];
extern MbEffectFn *const gPowDustHandlers[2]; /* MbEffect.phase */

void mb_pow_dust_start(struct MbEffect *effect);
void mb_pow_dust_draw(const struct MbOam *list, s32 x, s32 y);
void mb_pow_dust_fade(struct MbEffect *effect);
void mb_pow_dust_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_POW_DUST_H */
