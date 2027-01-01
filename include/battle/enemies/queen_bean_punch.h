#ifndef GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H
#define GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H

#include "global.h"

struct Actor;

bool queen_bean_throw_start(Actor *obj);
bool queen_bean_punch_start_near(Actor *obj);
bool queen_bean_punch_start_far(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H */
