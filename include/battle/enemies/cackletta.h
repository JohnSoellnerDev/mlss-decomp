#ifndef GUARD_BATTLE_ENEMIES_CACKLETTA_H
#define GUARD_BATTLE_ENEMIES_CACKLETTA_H

#include "global.h"

struct Actor;

u32 cackletta_holes(struct Actor *obj);

u32 cackletta_thunder(struct Actor *obj);

void cackletta_thunder_both_lower(struct Actor *obj);
void cackletta_thunder_both_strike(struct Actor *obj);
void thunder_both_strike(struct Actor *obj);
u32 cackletta_thunder_both(struct Actor *obj);

u32 cackletta_bats(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CACKLETTA_H */
