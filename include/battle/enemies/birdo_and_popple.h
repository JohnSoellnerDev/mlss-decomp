#ifndef GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H
#define GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H

#include "global.h"

struct Actor;

u32 popple_throw(struct Actor *obj);
u32 popple_blows(struct Actor *obj);
u32 popple_dash(struct Actor *obj);
u32 egg_hatch(struct Actor *obj);
u32 egg_roll(struct Actor *obj);

u32 birdo_volley(struct Actor *obj);
u32 birdo_inhale(struct Actor *obj);
u32 birdo_lay_egg(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H */
