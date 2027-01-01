#ifndef GUARD_BATTLE_ENEMIES_CLUMPH_H
#define GUARD_BATTLE_ENEMIES_CLUMPH_H

#include "global.h"

struct Actor;

s32 clumph_slow_quake(Actor *obj);
s32 clumph_quake(Actor *obj);

void clumph_init(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CLUMPH_H */
