#ifndef GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H
#define GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H

#include "global.h"

struct Actor;
struct ActorPart;

bool mecha_chomp_launch_feint(Actor *obj);
bool mecha_chomp_launch(Actor *obj);

void mecha_chomp_init(ActorPart *part);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H */
