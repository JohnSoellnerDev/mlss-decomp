#ifndef GUARD_HERO_BROS_CHARGE_H
#define GUARD_HERO_BROS_CHARGE_H

#include "global.h"

struct Actor;

/* Bros charge moves: random-jump orbit, charge-release and hold-decay wind-up, release, orbiting child and
 * jump arc. */

u32 random_jump_a(struct Actor *self);
u32 random_jump_b(struct Actor *self);
void random_jump_spawn_orbit_child_a(struct Actor *self);
void random_jump_orbit_step_a(struct Actor *self);
void random_jump_orbit_step_b(struct Actor *self);
void random_jump_orbit_hold_a(struct Actor *self);
void random_jump_orbit_circle_a(struct Actor *self);
void random_jump_spawn_orbit_child_b(struct Actor *self);
void random_jump_orbit_step_c(struct Actor *self);
void random_jump_orbit_step_d(struct Actor *self);
void random_jump_orbit_hold_b(struct Actor *self);
void random_jump_orbit_circle_b(struct Actor *self);
void random_jump_orbit_end_b(struct Actor *self);
void orbit_timer_b(struct Actor *self);
void random_jump_orbit_end_a(struct Actor *self);
void orbit_timer_a(struct Actor *self);
void random_jump_end_action_if_pose_visible(struct Actor *self);
u32 random_jump_setup_slot_spawn(struct Actor *self);
void random_jump_start_jump_arc_f(struct Actor *self);
void random_jump_timer_arc_f(struct Actor *self);
void random_jump_start_jump_arc_e(struct Actor *self);
void random_jump_timer_arc_e(struct Actor *self);
u32 random_jump_dispatch_slot_random_jump(struct Actor *self);
void random_jump_dispatch_slot_spawn(struct Actor *self);
void hold_orbit_arc_rise_f(struct Actor *self);
void hold_orbit_arc_rise_e(struct Actor *self);
void arc_land_f(struct Actor *self);
void hold_orbit_arc_land_e(struct Actor *self);
void finish_if_pose_visible_g(struct Actor *self);
void finish_if_pose_visible_h(struct Actor *self);
s32 hold_orbit_random_pause_jump_a(struct Actor *self);
s32 hold_orbit_random_pause_jump_b(struct Actor *self);
void hold_orbit_spawn_orbit_child_b(struct Actor *self);
void hold_charge_a(struct Actor *self);
void charge_release_hold_release_a(struct Actor *self);
void charge_release_hold_idle_a(struct Actor *self);
void charge_release_orbit_circle_a(struct Actor *self);
void charge_release_spawn_orbit_child_a(struct Actor *self);
void charge_release_hold_step_a(struct Actor *self);
void hold_release_b(struct Actor *self);
void charge_release_hold_idle_b(struct Actor *self);
void charge_release_orbit_circle_b(struct Actor *self);
void step_end_action_a(struct Actor *self);
void charge_release_timer_start_orbit_b(struct Actor *self);
void step_end_action_b(struct Actor *self);
void charge_release_timer_start_orbit_a(struct Actor *self);
void charge_release_end_action_if_busy(struct Actor *self);
s32 charge_release_setup_slot_state(struct Actor *self);
void charge_release_start_jump_arc_a(struct Actor *self);
void timer_start_jump_a(struct Actor *self);
void charge_release_start_jump_arc_b(struct Actor *self);
void timer_start_jump_b(struct Actor *self);
s32 charge_release_dispatch_slot_random_jump(struct Actor *self);
void charge_release_dispatch_slot_spawn(struct Actor *self);
void charge_release_arc_rise_a(struct Actor *self);
void charge_release_arc_rise_b(struct Actor *self);
void charge_release_arc_land_a(struct Actor *self);
void charge_release_arc_land_b(struct Actor *self);
void charge_release_finish_if_pose_visible_a(struct Actor *self);
void charge_release_finish_if_pose_visible_b(struct Actor *self);
void charge_release_spawn_orbit_child_c(struct Actor *self);
void hold_charge_b(struct Actor *self);
void hold_release_c(struct Actor *self);
void hold_decay_hold_idle_a(struct Actor *self);
void hold_decay_orbit_step_a(struct Actor *self);
void hold_decay_spawn_orbit_child(struct Actor *self);
void hold_decay_hold_step_a(struct Actor *self);
void hold_decay_hold_release_a(struct Actor *self);
void hold_decay_hold_idle_b(struct Actor *self);
void hold_decay_orbit_step_b(struct Actor *self);
void step_end_action_23(struct Actor *self);
void hold_decay_timer_start_orbit_b(struct Actor *self);
void step_end_action_19(struct Actor *self);
void hold_decay_timer_start_orbit_a(struct Actor *self);
void hold_decay_end_action_if_busy(struct Actor *self);
u32 hold_decay_setup_slot_state(struct Actor *self);
u32 hold_decay_dispatch_slot_pause_jump(struct Actor *self);
void hold_decay_dispatch_slot_spawn(struct Actor *self);
u32 hold_decay_random_pause_jump_a(struct Actor *self);
u32 hold_decay_random_pause_jump_b(struct Actor *self);
void hold_decay_start_jump_arc_a(struct Actor *self);
void hold_decay_jump_timer_arc_a(struct Actor *self);
void hold_decay_start_jump_arc_b(struct Actor *self);
void hold_decay_jump_timer_arc_b(struct Actor *self);
void hold_decay_arc_rise_a(struct Actor *self);
void hold_decay_arc_rise_b(struct Actor *self);
void hold_decay_arc_land_a(struct Actor *self);
void hold_decay_arc_land_b(struct Actor *self);
void hold_decay_finish_if_pose_visible_a(struct Actor *self);
void hold_decay_finish_if_pose_visible_b(struct Actor *self);

#endif /* GUARD_HERO_BROS_CHARGE_H */
