#ifndef GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H
#define GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H

#include "global.h"

struct Actor;

s32 mecha_chomp_launch_feint(struct Actor *obj);
s32 mecha_chomp_launch(struct Actor *obj);

void mecha_chomp_init(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H */
