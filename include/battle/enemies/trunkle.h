#ifndef GUARD_BATTLE_ENEMIES_TRUNKLE_H
#define GUARD_BATTLE_ENEMIES_TRUNKLE_H

#include "global.h"

struct Actor;

s32 trunkle_roll(Actor *obj);

s32 trunkle_punch(Actor *obj);
s32 trunkle_inhale(Actor *obj);
s32 trunkle_shoot_both(Actor *obj);
s32 trunkle_shoot_luigi(Actor *obj);
s32 trunkle_shoot_mario(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_TRUNKLE_H */
