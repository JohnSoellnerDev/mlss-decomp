#ifndef GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H
#define GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H

#include "global.h"

struct Actor;

u32 popple_throw(Actor *obj);
u32 popple_blows(Actor *obj);
u32 popple_dash(Actor *obj);
u32 egg_hatch(Actor *obj);
u32 egg_roll(Actor *obj);

u32 birdo_volley(Actor *obj);
u32 birdo_inhale(Actor *obj);
u32 birdo_lay_egg(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H */
