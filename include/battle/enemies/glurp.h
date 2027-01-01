#ifndef GUARD_BATTLE_ENEMIES_GLURP_H
#define GUARD_BATTLE_ENEMIES_GLURP_H

#include "global.h"

struct Actor;

s32 glurp_cover(Actor *obj);
bool glurp_spit(Actor *obj);
bool glurp_strike(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GLURP_H */
