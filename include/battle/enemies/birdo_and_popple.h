#ifndef GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H
#define GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H

#include "global.h"

struct Actor;

bool popple_throw(Actor *obj);
bool popple_blows(Actor *obj);
bool popple_dash(Actor *obj);
bool egg_hatch(Actor *obj);
bool egg_roll(Actor *obj);

bool birdo_volley(Actor *obj);
bool birdo_inhale(Actor *obj);
bool birdo_lay_egg(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BIRDO_AND_POPPLE_H */
