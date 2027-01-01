#ifndef GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H
#define GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H

#include "global.h"

struct Actor;
struct ActorPart;

bool mecha_blooper_rebuild(Actor *obj);

bool mecha_blooper_launch(Actor *obj);
u32 bullet_bill_launch(Actor *obj);

void mecha_blooper_init(ActorPart *part);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H */
