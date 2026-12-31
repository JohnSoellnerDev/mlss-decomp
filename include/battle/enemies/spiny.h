#ifndef GUARD_BATTLE_ENEMIES_SPINY_H
#define GUARD_BATTLE_ENEMIES_SPINY_H

#include "global.h"

struct Actor;

u32 spiny_charge(struct Actor *obj);
u32 spiny_roll(struct Actor *obj);
u32 spiny_random(struct Actor *obj);

void unused_shot_fly(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SPINY_H */
