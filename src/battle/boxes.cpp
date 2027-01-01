/* The boxes of the sprites in a battle, where they touch each other */

#include "global.h"
#include "battle/battle_draw.h"

s8 gEnemyBoxes[] = {
#include "data/battle/boxes/gEnemyBoxes.inc"
};

s8 gBroBoxes[] = {
#include "data/battle/boxes/gBroBoxes.inc"
};

s16 gEnemyBoxOffsets[] = {
#include "data/battle/boxes/gEnemyBoxOffsets.inc"
};

s16 gBroBoxOffsets[] = {
#include "data/battle/boxes/gBroBoxOffsets.inc"
};
