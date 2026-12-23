#ifndef GUARD_MARIO_BROS_BLOCK_H
#define GUARD_MARIO_BROS_BLOCK_H

#include "global.h"

struct MbPlayer;

void mb_block_hit(struct MbPlayer *player, s16 x, s16 y, u8 cell);
u16 mb_place_slot(struct MbPlayer *player, s16 x, s16 y, u8 cell);
void mb_effect_attach(struct MbPlayer *player);
void mb_effect_burst_spawn(s32 x, s32 y, s32 otherX, s32 otherY);

#endif /* GUARD_MARIO_BROS_BLOCK_H */
