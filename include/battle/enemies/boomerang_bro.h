#ifndef GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H
#define GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H

#include "global.h"

struct Actor;

void boomerang_loop_start(struct Actor *obj);

u32 boomerang_bro_throw_straight(struct Actor *obj);
u32 boomerang_bro_throw_wide(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BOOMERANG_BRO_H */
