#ifndef GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H
#define GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H

#include "global.h"

struct Actor;
struct ActorPart;

u32 jojora_taunt(Actor *obj);
bool jojora_freeze(Actor *obj);
bool sister_roll(Actor *obj);
bool sister_hug(Actor *obj);

void sister_init_look_1(ActorPart *part);
void sister_init_look_0(ActorPart *part);

#endif /* GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H */
