#ifndef GUARD_BATTLE_BROS_FLEE_H
#define GUARD_BATTLE_BROS_FLEE_H

#include "global.h"

struct Actor;

u32 flee_start(struct Actor *self);

void flee_coins_fall(struct Actor *self);
void flee_drop_coin(struct Actor *self);

u32 flee_carrying_start(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_FLEE_H */
