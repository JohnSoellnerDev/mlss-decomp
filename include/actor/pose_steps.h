#ifndef GUARD_ACTOR_POSE_STEPS_H
#define GUARD_ACTOR_POSE_STEPS_H

#include "global.h"

struct Actor;

/* Attacks of the Sniper Bill (a shot, then itself as a bullet), the Glurp (three attacks at close range) and
 * the Goomdiver (a hop, and a swim along a curved path). */

void sniper_bill_fire_aim(struct Actor *obj);
void sniper_bill_fire_shoot(struct Actor *obj);
void sniper_bill_fire_launch(struct Actor *obj);
void sniper_bill_fire_fly(struct Actor *obj);
void sniper_shot_fly_fast(struct Actor *obj);
void sniper_shot_fly_slow(struct Actor *obj);
s32 sniper_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind);
s32 sniper_bill_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
void sniper_bill_flame_wait(struct Actor *obj);
void sniper_bill_fire_return(struct Actor *obj);
void sniper_bill_fire_lean(struct Actor *obj);
s32 sniper_bill_fire_slow(struct Actor *obj);
s32 sniper_bill_fire_fast(struct Actor *obj);
void sniper_shot_fall(struct Actor *obj);
void sniper_bill_fire_stomped(struct Actor *obj);
void sniper_bill_fire_end(struct Actor *obj);
void sniper_bill_fire_start(struct Actor *obj);
void glurp_attack_approach(struct Actor *obj);
void glurp_spit_shoot(struct Actor *obj);
s32 glurp_spittle_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 glurp_spittle_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void glurp_spittle_start(struct Actor *obj);
void glurp_cover_arrive(struct Actor *obj);
void glurp_spit_arrive(struct Actor *obj);
void glurp_attack_go_home(struct Actor *obj);
void glurp_strike_arrive(struct Actor *obj);
s32 glurp_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 glurp_cover(struct Actor *obj);
s32 glurp_spit(struct Actor *obj);
s32 glurp_strike(struct Actor *obj);
void glurp_spittle_fly(struct Actor *obj);
void glurp_cover_wind_up(struct Actor *obj);
void glurp_spit_wind_up(struct Actor *obj);
void glurp_attack_back_home(struct Actor *obj);
void glurp_strike_wind_up(struct Actor *obj);
void glurp_attack_start(struct Actor *obj);
void glurp_hit_wait(struct Actor *obj);
void glurp_cover_hit(struct Actor *obj);
void glurp_spit_inhale(struct Actor *obj);
void glurp_attack_end(struct Actor *obj);
void glurp_attack_recover(struct Actor *obj);
void glurp_strike_raise(struct Actor *obj);
void glurp_spit_open_mouth(struct Actor *obj);
void glurp_strike_hit(struct Actor *obj);
void goomdiver_hop_start(struct Actor *obj);
void goomdiver_hop_fly(struct Actor *obj);
void goomdiver_swim_set_off(struct Actor *obj);
void goomdiver_swim_strike(struct Actor *obj);
void goomdiver_swim_pass(struct Actor *obj);
void goomdiver_swim_follow_path(struct Actor *obj);
void goomdiver_hop_land(struct Actor *obj);
s32 goomdiver_swim_path_2(struct Actor *obj);
s32 goomdiver_swim_path_1(struct Actor *obj);
s32 goomdiver_swim(struct Actor *obj);
s32 goomdiver_hop(struct Actor *obj);
void goomdiver_swim_go_home(struct Actor *obj);
void goomdiver_swim_aim(struct Actor *obj);
void goomdiver_swim_start(struct Actor *obj);
s32 goomdiver_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void goomdiver_swim_end(struct Actor *obj);
void goomdiver_swim_splash(struct Actor *obj);
void goomdiver_hit_wait(struct Actor *obj);
void goomdiver_swim_ready(struct Actor *obj);

#endif /* GUARD_ACTOR_POSE_STEPS_H */
