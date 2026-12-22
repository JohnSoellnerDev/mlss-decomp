#ifndef GUARD_HERO_BROS_RANDOM_PAUSE_H
#define GUARD_HERO_BROS_RANDOM_PAUSE_H

#include "global.h"

struct Actor;
struct Actor;

/* Random pause jumps and their jump-arc setup for the lead and second hero, including the hold-decay and
 * charge-release arcs. */

u32 random_jump_c(struct Actor *self);
u32 random_jump_d(struct Actor *self);
void hold_decay_start_jump_arc_c(struct Actor *self);
void hold_decay_jump_timer_arc_c(struct Actor *self);
void hold_decay_start_jump_arc_d(struct Actor *self);
void hold_decay_jump_timer_arc_d(struct Actor *self);
u32 dispatch_slot_random_jump_a(struct Actor *self);
void hold_decay_arc_rise_c(struct Actor *self);
void hold_decay_arc_rise_d(struct Actor *self);
void hold_decay_arc_land_c(struct Actor *self);
void hold_decay_arc_land_d(struct Actor *self);
void hold_decay_finish_if_pose_visible_c(struct Actor *self);
void hold_decay_finish_if_pose_visible_d(struct Actor *self);
u32 random_jump_e(struct Actor *self);
u32 random_jump_f(struct Actor *self);
void hold_decay_start_jump_arc_e(struct Actor *self);
void hold_decay_jump_timer_arc_e(struct Actor *self);
void hold_decay_start_jump_arc_f(struct Actor *self);
void hold_decay_jump_timer_arc_f(struct Actor *self);
u32 dispatch_slot_random_jump_b(struct Actor *self);
void hold_decay_arc_rise_e(struct Actor *self);
void hold_decay_arc_rise_f(struct Actor *self);
void hold_decay_arc_land_e(struct Actor *self);
void charge_release_arc_land_d(struct Actor *self);
void charge_release_finish_if_pose_visible_c(struct Actor *self);
void charge_release_finish_if_pose_visible_d(struct Actor *self);
u32 random_pause_jump_c(struct Actor *self);
u32 random_pause_jump_d(struct Actor *self);
void charge_release_start_jump_arc_c(struct Actor *self);
void timer_start_jump_c(struct Actor *self);
void charge_release_start_jump_arc_d(struct Actor *self);
void timer_start_jump_d(struct Actor *self);
u32 dispatch_slot_random_pause_jump(struct Actor *self);
void charge_release_arc_rise_c(struct Actor *self);
void charge_release_arc_rise_d(struct Actor *self);
void charge_release_arc_land_c(struct Actor *self);
void jump_arc_land(struct Actor *self);
void visible_action_204d(struct Actor *self);
void visible_action_2000(struct Actor *self);

#endif /* GUARD_HERO_BROS_RANDOM_PAUSE_H */
