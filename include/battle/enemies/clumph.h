#ifndef GUARD_BATTLE_ENEMIES_CLUMPH_H
#define GUARD_BATTLE_ENEMIES_CLUMPH_H

#include "global.h"

struct Actor;
struct ActorPart;

bool clumph_slow_quake(Actor *obj);
bool clumph_quake(Actor *obj);

void clumph_init(ActorPart *part);

#endif /* GUARD_BATTLE_ENEMIES_CLUMPH_H */
