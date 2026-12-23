#ifndef GUARD_MARIO_BROS_STAR_SPARKLE_H
#define GUARD_MARIO_BROS_STAR_SPARKLE_H

#include "global.h"

struct MbPlayer;

#define SPARKLE_COLOR 0xD8 /* the first of three colours in gMb.objPalette */

void mb_mover_spawn_effect(struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_STAR_SPARKLE_H */
