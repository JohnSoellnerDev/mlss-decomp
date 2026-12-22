#ifndef GUARD_ACTOR_PLACE_STEPS_H
#define GUARD_ACTOR_PLACE_STEPS_H

#include "global.h"

struct Actor;

/* Attacks of Trunkle: he shoots at one row or both, punches a hero again and again, rolls at one, or breathes
 * in, which draws things past the heroes. */

void trunkle_shoot_charge(struct Actor *obj);
void trunkle_shoot_fire(struct Actor *obj);
void trunkle_shot_1_approach(struct Actor *obj);
void trunkle_shot_1_pass(struct Actor *obj);
void trunkle_shot_2_approach(struct Actor *obj);
void trunkle_shot_2_pass(struct Actor *obj);
void trunkle_inhale_add_item(struct Actor *obj);
void inhaled_item_hop(struct Actor *obj);
void trunkle_inhale_pull(struct Actor *obj);
void trunkle_inhale_heal(struct Actor *obj);
s32 inhaled_item_touch(struct Actor *obj, struct Actor *owner, s32 kind);
void trunkle_punch_set_off(struct Actor *obj);
void trunkle_punch_run(struct Actor *obj);
void trunkle_punch_hit(struct Actor *obj);
void trunkle_punch_leave(struct Actor *obj);
void trunkle_punch_run_home(struct Actor *obj);
void trunkle_punch_next(struct Actor *obj);
void trunkle_roll_start(struct Actor *obj);
void trunkle_roll_run(struct Actor *obj);
void trunkle_roll_turn(struct Actor *obj);
void trunkle_roll_back(struct Actor *obj);
void trunkle_roll_get_up(struct Actor *obj);
void trunkle_roll_walk_home(struct Actor *obj);
s32 trunkle_roll_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 trunkle_roll_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void trunkle_roll_end(struct Actor *obj);
s32 trunkle_punch_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 trunkle_punch_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void trunkle_punch_end(struct Actor *obj);
void trunkle_punch_turn(struct Actor *obj);
void trunkle_punch_raise(struct Actor *obj);
void trunkle_inhale_scroll_out(struct Actor *obj);
void trunkle_inhale_swallow(struct Actor *obj);
void inhaled_item_vanish(struct Actor *obj);
void trunkle_shot_2_cross(struct Actor *obj);
void trunkle_shot_1_cross(struct Actor *obj);
s32 trunkle_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void trunkle_shoot_end(struct Actor *obj);
s32 trunkle_roll(struct Actor *obj);
s32 trunkle_punch(struct Actor *obj);
s32 trunkle_inhale(struct Actor *obj);
s32 trunkle_shoot_both(struct Actor *obj);
s32 trunkle_shoot_luigi(struct Actor *obj);
s32 trunkle_shoot_mario(struct Actor *obj);
void trunkle_roll_crouch(struct Actor *obj);
void trunkle_punch_start(struct Actor *obj);
void trunkle_inhale_start(struct Actor *obj);
void trunkle_shoot(struct Actor *obj);
void trunkle_inhale_open(struct Actor *obj);
void trunkle_shoot_aim(struct Actor *obj);
void trunkle_inhale_scroll_in(struct Actor *obj);

#endif /* GUARD_ACTOR_PLACE_STEPS_H */
