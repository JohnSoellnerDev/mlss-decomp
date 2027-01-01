#ifndef GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H
#define GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H

#include "global.h"

struct Actor;

void boomerang_loop_start(Actor *obj);

bool boomerang_bro_throw_straight(Actor *obj);
bool boomerang_bro_throw_wide(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H */
