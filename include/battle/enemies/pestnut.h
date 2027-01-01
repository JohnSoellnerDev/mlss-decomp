#ifndef GUARD_BATTLE_ENEMIES_PESTNUT_H
#define GUARD_BATTLE_ENEMIES_PESTNUT_H

#include "global.h"

struct Actor;

bool pestnut_sneak(Actor *obj);
bool pestnut_roll(Actor *obj);
u32 pestnut_random(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PESTNUT_H */
