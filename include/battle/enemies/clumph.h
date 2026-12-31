#ifndef GUARD_BATTLE_ENEMIES_CLUMPH_H
#define GUARD_BATTLE_ENEMIES_CLUMPH_H

#include "global.h"

struct Actor;

s32 clumph_slow_quake(struct Actor *obj);
s32 clumph_quake(struct Actor *obj);

void clumph_init(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CLUMPH_H */
