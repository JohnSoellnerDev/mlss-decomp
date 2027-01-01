#ifndef GUARD_BATTLE_ENEMIES_SWORM_H
#define GUARD_BATTLE_ENEMIES_SWORM_H

#include "global.h"

struct Actor;

u32 sworm_ambush(Actor *obj);
u32 sworm_bite(Actor *obj);
u32 sworm_random(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SWORM_H */
