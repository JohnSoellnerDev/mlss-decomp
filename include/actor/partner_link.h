#ifndef GUARD_ACTOR_PARTNER_LINK_H
#define GUARD_ACTOR_PARTNER_LINK_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of the Chuckolator (a wave along the ground, a shot from one of its arms, a charge) and Mom Piranha
 * (a fireball, and lashes from close up). */

void chuckolator_wave_walk(struct Actor *obj);
void chuckolator_wave_release(struct Actor *obj);
void chuckolator_wave_end(struct Actor *obj);
void chuckolator_wave_walk_home(struct Actor *obj);
void chuckolator_shoot_fire(struct Actor *obj);
void chuckolator_charge_approach(struct Actor *obj);
void chuckolator_charge_walk(struct Actor *obj);
void chuckolator_charge_strike(struct Actor *obj);
void chuckolator_charge_slide(struct Actor *obj);
void chuckolator_charge_go_home(struct Actor *obj);
s32 chuckolator_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 chuckolator_charge_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void chuckolator_charge_walk_home(struct Actor *obj);
s32 chuckolator_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind);
s32 chuckolator_shot_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void chuckolator_shot_pass(struct Actor *obj);
void chuckolator_shoot_end(struct Actor *obj);
s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 chuckolator_wave_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void chuckolator_wave_roll_home(struct Actor *obj);
void chuckolator_wave_roll(struct Actor *obj);
void chuckolator_wave_wait_home(struct Actor *obj);
void chuckolator_wave_walk_on(struct Actor *obj);
u32 chuckolator_charge(struct Actor *obj);
u32 chuckolator_shoot(struct Actor *obj);
u32 chuckolator_wave(struct Actor *obj);
void chuckolator_charge_start(struct Actor *obj);
void chuckolator_shot_gone(struct Actor *obj);
void chuckolator_shoot_start(struct Actor *obj);
void chuckolator_wave_caught(struct Actor *obj);
void chuckolator_wave_start(struct Actor *obj);
void chuckolator_shoot_raise(struct Actor *obj);
void chuckolator_shoot_aim(struct Actor *obj);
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
s32 mom_piranha_lash_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void mom_piranha_lash_walk_home(struct Actor *obj);
void mom_piranha_lash_swing_back(struct Actor *obj);
void mom_piranha_lash_wind_up(struct Actor *obj);
s32 mom_fireball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 mom_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind);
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

#endif /* GUARD_ACTOR_PARTNER_LINK_H */
