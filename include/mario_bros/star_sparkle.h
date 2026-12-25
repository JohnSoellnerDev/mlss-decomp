#ifndef GUARD_MARIO_BROS_STAR_SPARKLE_H
#define GUARD_MARIO_BROS_STAR_SPARKLE_H

#include "global.h"
#include "mario_bros/effect.h"

struct MbPlayer;

#define SPARKLE_COLOR    0xD8 /* the first of three colours in gMb.objPalette */
#define SPARKLE_PICTURES 5
#define SPARKLE_RATES    6

extern const u8 gStarSparkleTimes[SPARKLE_PICTURES];
extern const u16 gStarSparkleTiles[SPARKLE_PICTURES];

/* One comes in every frame in which none of these bits of the frame counter is set. */
extern const u16 gStarSparkleRates[SPARKLE_RATES];

void mb_star_sparkle_spawn(struct MbPlayer *player);
void mb_star_sparkle_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_STAR_SPARKLE_H */
