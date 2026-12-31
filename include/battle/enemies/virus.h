#ifndef GUARD_BATTLE_ENEMIES_VIRUS_H
#define GUARD_BATTLE_ENEMIES_VIRUS_H

#include "global.h"

struct Actor;

u32 yellow_virus_infect(struct Actor *obj);
u32 red_virus_infect(struct Actor *obj);
u32 blue_virus_infect(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_VIRUS_H */
