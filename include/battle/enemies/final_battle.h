#ifndef GUARD_BATTLE_ENEMIES_FINAL_BATTLE_H
#define GUARD_BATTLE_ENEMIES_FINAL_BATTLE_H

#include "global.h"

struct Actor;

void chain_balls_create(struct Actor *obj);
void chain_balls_rise(struct Actor *obj);
void chain_balls_wind_up(struct Actor *obj);
void chain_balls_swing(struct Actor *obj);
void chain_balls_draw_in(struct Actor *obj);
void chain_links_place(struct Actor *obj);
void twin_orbs_create(struct Actor *obj);
void twin_orbs_start(struct Actor *obj);
void twin_orbs_circle(struct Actor *obj);
void twin_orbs_fly_off(struct Actor *obj);
void twin_orbs_follow(struct Actor *obj);
s32 twin_orbs_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void twin_orbs_end(struct Actor *obj);
void chain_balls_end(struct Actor *obj);
void chain_balls_arrive(struct Actor *obj);
s32 twin_orbs(struct Actor *obj);
s32 chain_balls(struct Actor *obj);
void twin_orbs_charge(struct Actor *obj);
void chain_balls_charge(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_FINAL_BATTLE_H */
