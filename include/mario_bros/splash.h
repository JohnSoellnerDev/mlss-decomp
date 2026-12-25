#ifndef GUARD_MARIO_BROS_SPLASH_H
#define GUARD_MARIO_BROS_SPLASH_H

#include "global.h"
#include "mario_bros/effect.h"
#include "mario_bros/sprite.h"

#define SPLASH_PICTURES 5

/* upwards; from the upper edge downwards */
extern const struct MbOam *const gSplashSprites[2 * SPLASH_PICTURES];
extern const u8 gSplashFrames[10];           /* how long each picture stays */
extern MbEffectFn *const gSplashHandlers[2]; /* MbEffect.phase */

void mb_splash_start(struct MbEffect *effect);
void mb_splash_spray(struct MbEffect *effect);
void mb_splash_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_SPLASH_H */
