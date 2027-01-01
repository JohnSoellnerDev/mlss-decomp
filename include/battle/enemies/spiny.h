#ifndef GUARD_BATTLE_ENEMIES_SPINY_H
#define GUARD_BATTLE_ENEMIES_SPINY_H

#include "global.h"

struct Actor;

bool spiny_charge(Actor *obj);
bool spiny_roll(Actor *obj);
u32 spiny_random(Actor *obj);

void unused_shot_fly(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SPINY_H */
