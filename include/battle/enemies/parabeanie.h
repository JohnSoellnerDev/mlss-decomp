#ifndef GUARD_BATTLE_ENEMIES_PARABEANIE_H
#define GUARD_BATTLE_ENEMIES_PARABEANIE_H

#include "global.h"

struct Actor;

bool parabeanie_dash(Actor *obj);

bool parabeanie_swoop(Actor *obj);
u32 parabeanie_random(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PARABEANIE_H */
