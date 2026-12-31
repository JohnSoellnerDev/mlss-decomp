#ifndef GUARD_BATTLE_ENEMIES_SNIPER_BILL_H
#define GUARD_BATTLE_ENEMIES_SNIPER_BILL_H

#include "global.h"

struct Actor;

s32 sniper_bill_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);

s32 sniper_bill_fire_slow(struct Actor *obj);
s32 sniper_bill_fire_fast(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SNIPER_BILL_H */
