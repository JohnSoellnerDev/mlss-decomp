#ifndef GUARD_BATTLE_ENEMIES_TRUNKLE_H
#define GUARD_BATTLE_ENEMIES_TRUNKLE_H

#include "global.h"

struct Actor;

s32 trunkle_roll(struct Actor *obj);

s32 trunkle_punch(struct Actor *obj);
s32 trunkle_inhale(struct Actor *obj);
s32 trunkle_shoot_both(struct Actor *obj);
s32 trunkle_shoot_luigi(struct Actor *obj);
s32 trunkle_shoot_mario(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_TRUNKLE_H */
