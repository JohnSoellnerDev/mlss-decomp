#ifndef GUARD_BATTLE_ENEMIES_HAMMER_BRO_H
#define GUARD_BATTLE_ENEMIES_HAMMER_BRO_H

#include "global.h"

struct Actor;

u32 hammer_bro_jump_throw(struct Actor *obj);
u32 hammer_bro_throw(struct Actor *obj);
u32 hammer_bro_random(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HAMMER_BRO_H */
