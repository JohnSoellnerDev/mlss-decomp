#ifndef GUARD_BATTLE_BROS_FLEE_H
#define GUARD_BATTLE_BROS_FLEE_H

#include "global.h"

struct Actor;

u32 flee_start(Actor *self);

void flee_coins_fall(Actor *self);
void flee_drop_coin(Actor *self);

u32 flee_carrying_start(Actor *self);

#endif /* GUARD_BATTLE_BROS_FLEE_H */
