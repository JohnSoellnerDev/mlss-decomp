#ifndef GUARD_BATTLE_ENEMIES_MOM_PIRANHA_H
#define GUARD_BATTLE_ENEMIES_MOM_PIRANHA_H

#include "global.h"

struct Actor;

void mom_piranha_fireball_spit(struct Actor *obj);
void mom_fireball_fall(struct Actor *obj);
void mom_fireball_fly_back(struct Actor *obj);
void mom_fireball_return(struct Actor *obj);

void mom_piranha_lash_walk(struct Actor *obj);
void mom_piranha_lash_ready(struct Actor *obj);
void mom_piranha_lash_first(struct Actor *obj);
void mom_piranha_lash_second(struct Actor *obj);
void mom_piranha_lash_repeat(struct Actor *obj);
void mom_piranha_lash_go_home(struct Actor *obj);
s32 mom_piranha_lash_touch(struct Actor *obj, struct Actor *partner, s32 face);
void mom_piranha_lash_walk_home(struct Actor *obj);
void mom_piranha_lash_swing_back(struct Actor *obj);
void mom_piranha_lash_wind_up(struct Actor *obj);

s32 mom_fireball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 mom_fireball_touch(struct Actor *obj, struct Actor *partner, s32 face);
void mom_fireball_enemies_wait(struct Actor *obj);
void mom_fireball_gone(struct Actor *obj);
void mom_fireball_top(struct Actor *obj);
void mom_piranha_fireball_end(struct Actor *obj);

u32 mom_piranha_lash_other_hand(struct Actor *obj);
u32 mom_piranha_lash(struct Actor *obj);
u32 mom_piranha_fireball(struct Actor *obj);
void mom_piranha_lash_approach(struct Actor *obj);
void mom_piranha_fireball_start(struct Actor *obj);
void mom_piranha_fireball_inhale(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MOM_PIRANHA_H */
