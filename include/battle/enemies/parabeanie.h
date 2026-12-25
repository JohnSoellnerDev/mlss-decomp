#ifndef GUARD_BATTLE_ENEMIES_PARABEANIE_H
#define GUARD_BATTLE_ENEMIES_PARABEANIE_H

#include "global.h"

struct Actor;

void parabeanie_swoop_dive(struct Actor *obj);
void parabeanie_swoop_pull_up(struct Actor *obj);
void parabeanie_dash_run(struct Actor *obj);
void parabeanie_dash_back_off(struct Actor *obj);
void parabeanie_dash_go_home(struct Actor *obj);
void parabeanie_swoop_go_home(struct Actor *obj);
u32 parabeanie_dash(struct Actor *obj);

u32 parabeanie_swoop(struct Actor *obj);
u32 parabeanie_random(struct Actor *obj);
void parabeanie_dash_end(struct Actor *obj);

void parabeanie_dash_start(struct Actor *obj);
void parabeanie_swoop_end(struct Actor *obj);
void parabeanie_swoop_start(struct Actor *obj);
void parabeanie_dash_approach(struct Actor *obj);
void parabeanie_swoop_approach(struct Actor *obj);
void parabeanie_dash_descend(struct Actor *obj);
void parabeanie_swoop_aim(struct Actor *obj);
void parabeanie_dash_land(struct Actor *obj);

s32 parabeanie_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 parabeanie_dash_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 parabeanie_dash_touch(struct Actor *obj, struct Actor *partner, s32 face);

#endif /* GUARD_BATTLE_ENEMIES_PARABEANIE_H */
