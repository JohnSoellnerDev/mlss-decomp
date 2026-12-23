#ifndef GUARD_MARIO_BROS_STAR_H
#define GUARD_MARIO_BROS_STAR_H

#include "global.h"
#include "mario_bros/actor.h"

void mb_star_spawn(s32 x, s32 y);
void mb_star_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_STAR_H */
