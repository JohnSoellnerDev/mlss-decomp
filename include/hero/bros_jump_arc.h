#ifndef GUARD_HERO_BROS_JUMP_ARC_H
#define GUARD_HERO_BROS_JUMP_ARC_H

#include "global.h"

struct Actor;
struct Actor;

/* Hero jump arcs for the held-object fall, hold jumps and random jumps: rise, landing and finish checks. */

void enter_fall_a(struct Actor *self);
void fall_a(struct Actor *self);
void enter_fall_b(struct Actor *self);
void fall_b(struct Actor *self);
void hold_orbit_finish_if_pose_visible_c(struct Actor *self);
void hold_orbit_finish_if_pose_visible_d(struct Actor *self);
s32 dispatch_slot_jump(struct Actor *self);
s32 slot_begin_c(struct Actor *self);
s32 slot_begin_d(struct Actor *self);
void hold_orbit_start_jump_arc_c(struct Actor *self);
void hold_orbit_start_jump_arc_d(struct Actor *self);
void hold_orbit_arc_rise_c(struct Actor *self);
void hold_orbit_arc_rise_d(struct Actor *self);
void hold_orbit_arc_land_c(struct Actor *self);
void hold_orbit_arc_land_d(struct Actor *self);
void hold_orbit_finish_if_pose_visible_e(struct Actor *self);
void finish_if_pose_visible_f(struct Actor *self);
s32 dispatch_slot_list(struct Actor *self);
/* prototypes */
u32 random_jump_setup_list_slot_a(struct Actor *self);
u32 random_jump_setup_list_slot_b(struct Actor *self);
void random_jump_start_jump_arc_a(struct Actor *self);
void random_jump_start_jump_arc_b(struct Actor *self);
void random_jump_arc_rise_a(struct Actor *self);
void random_jump_arc_rise_b(struct Actor *self);
void random_jump_arc_land_a(struct Actor *self);
void random_jump_arc_land_b(struct Actor *self);
void random_jump_finish_if_pose_visible_a(struct Actor *self);
void random_jump_finish_if_pose_visible_b(struct Actor *self);
u32 dispatch_slot_begin_hold(struct Actor *self);
u32 begin_hold_a(struct Actor *self);
u32 begin_hold_b(struct Actor *self);
void random_jump_timer_arc_c(struct Actor *self);
void random_jump_timer_arc_d(struct Actor *self);
void random_jump_start_jump_arc_c(struct Actor *self);
void random_jump_start_jump_arc_d(struct Actor *self);
void random_jump_arc_rise_c(struct Actor *self);
void random_jump_arc_rise_d(struct Actor *self);
void random_jump_arc_land_c(struct Actor *self);
void random_jump_arc_land_d(struct Actor *self);
void random_jump_finish_if_pose_visible_c(struct Actor *self);
void random_jump_finish_if_pose_visible_d(struct Actor *self);

#endif /* GUARD_HERO_BROS_JUMP_ARC_H */
