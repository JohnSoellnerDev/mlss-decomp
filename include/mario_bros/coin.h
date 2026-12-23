#ifndef GUARD_MARIO_BROS_COIN_H
#define GUARD_MARIO_BROS_COIN_H

#include "global.h"

struct MbPlayer;

void mb_spawn_pipe_jump(s32 x, s32 y, u8 toRight);
void mb_spawn_kind7_from_obj(s32 x, s32 y, struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_COIN_H */
