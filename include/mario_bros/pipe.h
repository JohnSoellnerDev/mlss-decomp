#ifndef GUARD_MARIO_BROS_PIPE_H
#define GUARD_MARIO_BROS_PIPE_H

#include "global.h"

struct MbActor;

u8 mb_mover_claim_slot(struct MbActor *actor);
void mb_activate_mover(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_PIPE_H */
