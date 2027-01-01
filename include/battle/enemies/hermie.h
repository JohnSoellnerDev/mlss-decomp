#ifndef GUARD_BATTLE_ENEMIES_HERMIE_H
#define GUARD_BATTLE_ENEMIES_HERMIE_H

#include "global.h"

struct Actor;

u32 hermie_spit(Actor *obj);
u32 hermie_slam_other_claw(Actor *obj);

u32 hermie_slam(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HERMIE_H */
