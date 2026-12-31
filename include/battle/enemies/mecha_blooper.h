#ifndef GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H
#define GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H

#include "global.h"

struct Actor;

bool mecha_blooper_rebuild(struct Actor *obj);

u32 mecha_blooper_launch(struct Actor *obj);
u32 bullet_bill_launch(struct Actor *obj);

void mecha_blooper_init(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H */
