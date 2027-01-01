#ifndef GUARD_BATTLE_ENEMIES_TRUNKLE_H
#define GUARD_BATTLE_ENEMIES_TRUNKLE_H

#include "global.h"

struct Actor;

bool trunkle_roll(Actor *obj);

bool trunkle_punch(Actor *obj);
bool trunkle_inhale(Actor *obj);
bool trunkle_shoot_both(Actor *obj);
bool trunkle_shoot_luigi(Actor *obj);
bool trunkle_shoot_mario(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_TRUNKLE_H */
