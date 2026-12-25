#ifndef GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H
#define GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H

#include "global.h"

struct Actor;

void sister_hug_step_back(struct Actor *obj);
void sister_hug_approach(struct Actor *obj);
void sister_hug_leap(struct Actor *obj);
void sister_hug_reach(struct Actor *obj);
void sister_hug_grab(struct Actor *obj);
void sister_hug_release(struct Actor *obj);

void sister_roll_start(struct Actor *obj);
void sister_roll_launch(struct Actor *obj);
void sister_roll_fall(struct Actor *obj);
void sister_roll_run(struct Actor *obj);
void sister_roll_toss_hero(struct Actor *obj);
void sister_roll_hero_fly(struct Actor *obj);
void sister_roll_fly_back(struct Actor *obj);
void sister_roll_knocked_back(struct Actor *obj);

void jojora_freeze_approach(struct Actor *obj);
void jojora_freeze_strike(struct Actor *obj);
void jojora_ice_end(struct Actor *obj);
void jojora_freeze_end(struct Actor *obj);
void jojora_freeze_arrive(struct Actor *obj);
s32 sister_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 sister_roll_touch(struct Actor *obj, struct Actor *partner, s32 face);
void sister_roll_walk_off(struct Actor *obj);

s32 sister_hug_touch(struct Actor *obj, struct Actor *partner, s32 face);
void sister_roll_walk_home(struct Actor *obj);
void sister_hug_home(struct Actor *obj);
void hero_held_wait(struct Actor *obj);
void sister_hug_arrive(struct Actor *obj);
void sister_hug_wait(struct Actor *obj);

u32 jojora_taunt(struct Actor *obj);
u32 jojora_freeze(struct Actor *obj);
u32 sister_roll(struct Actor *obj);
u32 sister_hug(struct Actor *obj);

void sister_init_look_1(struct Actor *obj);
void sister_init_look_0(struct Actor *obj);
void jojora_taunt_walk(struct Actor *obj);
void jojora_freeze_wind_up(struct Actor *obj);
void sister_roll_curl_up(struct Actor *obj);
void sister_hug_wind_up(struct Actor *obj);
void sister_add_half_1(struct Actor *obj);
void sister_add_half_0(struct Actor *obj);
void jojora_taunt_arrive(struct Actor *obj);
void jojora_taunt_wait(struct Actor *obj);
void jojora_taunt_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_JOJORA_FRIENDS_H */
