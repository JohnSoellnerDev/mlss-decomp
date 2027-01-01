#ifndef GUARD_BATTLE_ENEMIES_PIRANHA_BEAN_H
#define GUARD_BATTLE_ENEMIES_PIRANHA_BEAN_H

#include "global.h"

struct Actor;

u32 unused_dash(Actor *obj);

bool piranha_bean_boomerang(Actor *obj);
bool piranha_bean_spit(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PIRANHA_BEAN_H */
