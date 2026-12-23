#ifndef GUARD_MARIO_BROS_HEART_H
#define GUARD_MARIO_BROS_HEART_H

#include "global.h"

struct MbActor;

void mb_heart_spawn(s32 x, s32 y);
void mb_heart_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_HEART_H */
