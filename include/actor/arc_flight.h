#ifndef GUARD_ACTOR_ARC_FLIGHT_H
#define GUARD_ACTOR_ARC_FLIGHT_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of the Fuzzbush (throws burrs that bounce past the heroes), the Blue, Red and Yellow Virus (jump into
 * the hero) and the Ice Snifit (a block of ice that slides at the hero, or a volley of shots). */

void fuzzbush_throw_release(struct Actor *obj);
void burr_fly(struct Actor *obj);
s32 burr_touch(struct Actor *obj, struct Actor *other, s32 kind);
void fuzzbush_throw_recover(struct Actor *obj);
u32 fuzzbush_throw_other_first(struct Actor *obj);
u32 fuzzbush_throw(struct Actor *obj);
void fuzzbush_throw_next(struct Actor *obj);
void fuzzbush_throw_start(struct Actor *obj);
void fuzzbush_throw_end(struct Actor *obj);
void fuzzbush_throw_walk(struct Actor *obj);
void fuzzbush_throw_arrive(struct Actor *obj);
void fuzzbush_throw_shake(struct Actor *obj);
void fuzzbush_throw_raise(struct Actor *obj);
void virus_infect_approach(struct Actor *obj);
void virus_infect_arrive(struct Actor *obj);
void virus_infect_step(struct Actor *obj);
void virus_infect_enter(struct Actor *obj);
void virus_infect_fly_back(struct Actor *obj);
s32 virus_ignore_touch(struct Actor *obj, struct Actor *partner, s32 kind);
s32 virus_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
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
void ice_snifit_toss_throw(struct Actor *obj);
void ice_block_fly(struct Actor *obj);
void ice_snifit_shoot_approach(struct Actor *obj);
void ice_snifit_shoot_fire(struct Actor *obj);
void ice_snifit_shoot_next(struct Actor *obj);
s32 ice_shot_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 ice_shot_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void ice_shot_fly(struct Actor *obj);
void ice_snifit_shoot_arrive(struct Actor *obj);
s32 ice_block_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind);
void ice_block_slide(struct Actor *obj);
void ice_snifit_toss_end(struct Actor *obj);
u32 ice_snifit_shoot(struct Actor *obj);
u32 ice_snifit_toss(struct Actor *obj);
void ice_shot_fall(struct Actor *obj);
void ice_shot_burst(struct Actor *obj);
void ice_snifit_shoot_charge(struct Actor *obj);
void ice_block_remove(struct Actor *obj);
void ice_snifit_toss_start(struct Actor *obj);
void ice_snifit_toss_raise(struct Actor *obj);

#endif /* GUARD_ACTOR_ARC_FLIGHT_H */
