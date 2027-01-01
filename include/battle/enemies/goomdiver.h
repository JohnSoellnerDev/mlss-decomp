#ifndef GUARD_BATTLE_ENEMIES_GOOMDIVER_H
#define GUARD_BATTLE_ENEMIES_GOOMDIVER_H

#include "global.h"

struct Actor;

s32 goomdiver_swim_path_2(Actor *obj);
s32 goomdiver_swim_path_1(Actor *obj);
bool goomdiver_swim(Actor *obj);
bool goomdiver_hop(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOOMDIVER_H */
