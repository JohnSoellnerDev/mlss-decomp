#ifndef GUARD_BATTLE_ENEMIES_SWORM_H
#define GUARD_BATTLE_ENEMIES_SWORM_H

#include "global.h"

struct Actor;

u32 sworm_ambush(struct Actor *obj);
u32 sworm_bite(struct Actor *obj);
u32 sworm_random(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SWORM_H */
