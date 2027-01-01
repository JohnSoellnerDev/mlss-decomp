#ifndef GUARD_BATTLE_ENEMIES_HERMIE_H
#define GUARD_BATTLE_ENEMIES_HERMIE_H

#include "global.h"

struct Actor;

bool hermie_spit(Actor *obj);
bool hermie_slam_other_claw(Actor *obj);

bool hermie_slam(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_HERMIE_H */
