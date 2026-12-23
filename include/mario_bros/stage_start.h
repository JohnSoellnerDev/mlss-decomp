#ifndef GUARD_MARIO_BROS_STAGE_START_H
#define GUARD_MARIO_BROS_STAGE_START_H

#include "global.h"

struct MbActor;

void mb_update_actors(void);
void mb_init_actors(void);
void mb_reset_actor(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_STAGE_START_H */
