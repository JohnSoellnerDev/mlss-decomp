#ifndef GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H
#define GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H

#include "global.h"

struct Actor;

s32 mecha_chomp_launch_feint(Actor *obj);
s32 mecha_chomp_launch(Actor *obj);

void mecha_chomp_init(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H */
