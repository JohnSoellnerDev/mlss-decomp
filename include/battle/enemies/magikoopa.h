#ifndef GUARD_BATTLE_ENEMIES_MAGIKOOPA_H
#define GUARD_BATTLE_ENEMIES_MAGIKOOPA_H

#include "global.h"

struct Actor;

bool magikoopa_cast_looping_ring(Actor *obj);
bool magikoopa_cast_sweeping_ring(Actor *obj);
bool magikoopa_cast_falling_ring(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MAGIKOOPA_H */
