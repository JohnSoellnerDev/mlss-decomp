#ifndef GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H
#define GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H

#include "global.h"

struct Actor;

u32 queen_bean_throw_start(struct Actor *obj);
u32 queen_bean_punch_start_near(struct Actor *obj);
u32 queen_bean_punch_start_far(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_QUEEN_BEAN_PUNCH_H */
