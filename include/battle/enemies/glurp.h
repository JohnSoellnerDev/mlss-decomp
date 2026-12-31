#ifndef GUARD_BATTLE_ENEMIES_GLURP_H
#define GUARD_BATTLE_ENEMIES_GLURP_H

#include "global.h"

struct Actor;

s32 glurp_cover(struct Actor *obj);
s32 glurp_spit(struct Actor *obj);
s32 glurp_strike(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GLURP_H */
