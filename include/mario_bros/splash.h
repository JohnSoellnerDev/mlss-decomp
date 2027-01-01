#ifndef GUARD_MARIO_BROS_SPLASH_H
#define GUARD_MARIO_BROS_SPLASH_H

#include "global.h"
#include "mario_bros/effect.h"
#include "mario_bros/sprite.h"

#define SPLASH_PICTURES 5

void mb_splash_start(struct MbEffect *effect);
void mb_splash_spray(struct MbEffect *effect);
void mb_splash_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_SPLASH_H */
