#ifndef GUARD_MARIO_BROS_DUST_H
#define GUARD_MARIO_BROS_DUST_H

#include "global.h"
#include "mario_bros/effect.h"

#define DUST_PICTURES 5

extern const u16 gDustTiles[DUST_PICTURES];

void mb_dust_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_DUST_H */
