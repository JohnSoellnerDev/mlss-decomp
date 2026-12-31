#ifndef GUARD_BATTLE_ENEMIES_PESTNUT_H
#define GUARD_BATTLE_ENEMIES_PESTNUT_H

#include "global.h"

struct Actor;

u32 pestnut_sneak(struct Actor *obj);
u32 pestnut_roll(struct Actor *obj);
u32 pestnut_random(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PESTNUT_H */
