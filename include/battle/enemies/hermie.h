#ifndef GUARD_BATTLE_ENEMIES_HERMIE_H
#define GUARD_BATTLE_ENEMIES_HERMIE_H

#include "global.h"

struct Actor;

u32 hermie_spit(struct Actor *obj);
u32 hermie_slam_other_claw(struct Actor *obj);

u32 hermie_slam(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HERMIE_H */
