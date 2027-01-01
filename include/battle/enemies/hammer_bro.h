#ifndef GUARD_BATTLE_ENEMIES_HAMMER_BRO_H
#define GUARD_BATTLE_ENEMIES_HAMMER_BRO_H

#include "global.h"

struct Actor;

bool hammer_bro_jump_throw(Actor *obj);
bool hammer_bro_throw(Actor *obj);
u32 hammer_bro_random(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HAMMER_BRO_H */
