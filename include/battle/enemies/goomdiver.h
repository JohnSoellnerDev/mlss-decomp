#ifndef GUARD_BATTLE_ENEMIES_GOOMDIVER_H
#define GUARD_BATTLE_ENEMIES_GOOMDIVER_H

#include "global.h"

struct Actor;

s32 goomdiver_swim_path_2(struct Actor *obj);
s32 goomdiver_swim_path_1(struct Actor *obj);
s32 goomdiver_swim(struct Actor *obj);
s32 goomdiver_hop(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOOMDIVER_H */
