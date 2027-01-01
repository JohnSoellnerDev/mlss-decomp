#ifndef GUARD_BATTLE_ENEMIES_SNIPER_BILL_H
#define GUARD_BATTLE_ENEMIES_SNIPER_BILL_H

#include "global.h"

struct Actor;

s32 sniper_bill_hit_by_jump(Actor *obj, Actor *partner, s32 face);

bool sniper_bill_fire_slow(Actor *obj);
bool sniper_bill_fire_fast(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SNIPER_BILL_H */
