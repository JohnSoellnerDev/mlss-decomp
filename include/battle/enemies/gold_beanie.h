#ifndef GUARD_BATTLE_ENEMIES_GOLD_BEANIE_H
#define GUARD_BATTLE_ENEMIES_GOLD_BEANIE_H

#include "global.h"

struct Actor;

void gold_beanie_flee_run(struct Actor *obj);
void gold_beanie_flee_part_way(struct Actor *obj);
void gold_beanie_flee_on(struct Actor *obj);
void gold_beanie_flee_taunt(struct Actor *obj);
void gold_beanie_flee_gone(struct Actor *obj);
u32 gold_beanie_flee(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOLD_BEANIE_H */
