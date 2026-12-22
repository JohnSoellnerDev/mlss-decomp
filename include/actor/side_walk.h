#ifndef GUARD_ACTOR_SIDE_WALK_H
#define GUARD_ACTOR_SIDE_WALK_H

#include "global.h"

struct Actor;

/* Attacks of Hermie III (slams a claw, spits shots), the Oho Jee (circles the heroes or runs around them), the
 * four sisters Chucklissa, Hoohoolia, Oholina and Teeheena (a hug, and a roll that carries the hero away) and
 * Jojora. */

void hermie_slam_wait(struct Actor *obj);
void hermie_slam_strike(struct Actor *obj);
void hermie_spit_shoot(struct Actor *obj);
void hermie_shot_aim(struct Actor *obj);
void hermie_shot_fly(struct Actor *obj);
s32 hermie_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 hermie_shot_touch(struct Actor *obj, struct Actor *other, s32 kind);
void hermie_spit_next(struct Actor *obj);
s32 hermie_claw_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind);
s32 hermie_claw_touch(struct Actor *obj, struct Actor *other, s32 kind);
void hermie_slam_follow_through(struct Actor *obj);
void hermie_slam_switch(struct Actor *obj);
void hermie_slam_raise(struct Actor *obj);
u32 hermie_spit(struct Actor *obj);
u32 hermie_slam_other_claw(struct Actor *obj);
u32 hermie_slam(struct Actor *obj);
void hermie_spit_wait(struct Actor *obj);
void hermie_spit_start(struct Actor *obj);
void hermie_slam_end(struct Actor *obj);
void hermie_slam_start(struct Actor *obj);
void hermie_spit_open(struct Actor *obj);
void oho_jee_circle_hop_down(struct Actor *obj);
void oho_jee_circle_set_off(struct Actor *obj);
void oho_jee_circle_run(struct Actor *obj);
void oho_jee_round_hop_down(struct Actor *obj);
void oho_jee_round_begin(struct Actor *obj);
void oho_jee_round_side_1(struct Actor *obj);
void oho_jee_round_side_2(struct Actor *obj);
void oho_jee_round_side_3(struct Actor *obj);
void oho_jee_round_side_4(struct Actor *obj);
void oho_jee_round_arrive(struct Actor *obj);
s32 oho_jee_circle_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void oho_jee_round_end(struct Actor *obj);
void oho_jee_circle_end(struct Actor *obj);
void oho_jee_circle_arrive(struct Actor *obj);
u32 oho_jee_round(struct Actor *obj);
u32 oho_jee_circle(struct Actor *obj);
void oho_jee_round_set_off(struct Actor *obj);
void oho_jee_round_hop_up(struct Actor *obj);
void oho_jee_circle_hop_up(struct Actor *obj);
s32 oho_jee_round_touch(struct Actor *obj, struct Actor *part, s32 kind);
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
s32 sister_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 sister_roll_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void sister_roll_walk_off(struct Actor *obj);
s32 sister_hug_touch(struct Actor *obj, struct Actor *partner, s32 kind);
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

#endif /* GUARD_ACTOR_SIDE_WALK_H */
