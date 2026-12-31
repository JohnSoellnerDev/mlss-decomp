#ifndef GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H
#define GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H

#include "global.h"

struct Actor;

u32 jojora_taunt(struct Actor *obj);
u32 jojora_freeze(struct Actor *obj);
u32 sister_roll(struct Actor *obj);
u32 sister_hug(struct Actor *obj);

void sister_init_look_1(struct Actor *obj);
void sister_init_look_0(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H */
