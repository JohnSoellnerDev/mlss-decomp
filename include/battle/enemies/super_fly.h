#ifndef GUARD_BATTLE_ENEMIES_SUPER_FLY_H
#define GUARD_BATTLE_ENEMIES_SUPER_FLY_H

#include "global.h"

struct Actor;

void super_fly_hop_approach(struct Actor *obj);
void super_fly_hop_approach_fly(struct Actor *obj);
void super_fly_hop_next(struct Actor *obj);
void super_fly_hop_halfway_fly(struct Actor *obj);
void super_fly_hop_onto_hero(struct Actor *obj);
void super_fly_hop_onto_hero_fly(struct Actor *obj);
void super_fly_hop_home(struct Actor *obj);
void super_fly_hop_home_fly(struct Actor *obj);
void super_fly_hop_in_place_fly(struct Actor *obj);
void super_fly_hop_in_place(struct Actor *obj);
u32 super_fly_hop(struct Actor *obj);
void super_fly_hop_start(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SUPER_FLY_H */
