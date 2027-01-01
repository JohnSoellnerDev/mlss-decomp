#ifndef GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H
#define GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H

#include "global.h"

struct Actor;

u32 jojora_taunt(Actor *obj);
u32 jojora_freeze(Actor *obj);
u32 sister_roll(Actor *obj);
u32 sister_hug(Actor *obj);

void sister_init_look_1(Actor *obj);
void sister_init_look_0(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H */
