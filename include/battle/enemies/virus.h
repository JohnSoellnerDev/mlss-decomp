#ifndef GUARD_BATTLE_ENEMIES_VIRUS_H
#define GUARD_BATTLE_ENEMIES_VIRUS_H

#include "global.h"

struct Actor;

void virus_infect_approach(struct Actor *obj);
void virus_infect_arrive(struct Actor *obj);
void virus_infect_step(struct Actor *obj);
void virus_infect_enter(struct Actor *obj);
void virus_infect_fly_back(struct Actor *obj);

s32 virus_ignore_touch(struct Actor *obj, struct Actor *partner, s32 face);
s32 virus_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void virus_effect_wait(struct Actor *obj);
void virus_infect_leave(struct Actor *obj);
void virus_host_wait(struct Actor *obj);
void virus_infect_step_back(struct Actor *obj);

u32 yellow_virus_infect(struct Actor *obj);
u32 red_virus_infect(struct Actor *obj);
u32 blue_virus_infect(struct Actor *obj);

void virus_hit_wait(struct Actor *obj);
void virus_infect_start(struct Actor *obj);
void virus_knocked_back(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_VIRUS_H */
