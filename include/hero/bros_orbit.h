#ifndef GUARD_HERO_BROS_ORBIT_H
#define GUARD_HERO_BROS_ORBIT_H

#include "global.h"

struct Actor;
struct HoldActor;

/* Hero orbit moves: the child swung round the hero, the jump-orbit and hold-orbit states, with their wind-up, release and landing. */

s32 dispatch_slot_by_flags(struct Actor *hero);
s32 try_park_in_slot(struct Actor *hero);
void slot_wait_then_resume(struct Actor *hero);
s32 setup_slot_by_flags(struct Actor *hero);
s32 poll_action_end(struct Actor *obj);
void end_action_if_done(struct Actor *obj);
void orbit_slots_spawn_orbit_child(struct Actor *obj);
void orbit_slots_orbit_step_a(struct Actor *obj);
void orbit_slots_orbit_step_b(struct Actor *obj);
void hold_then_orbit(struct Actor *obj);
void orbit_position_a(struct Actor *obj);
void finish_orbit(struct Actor *obj);
void orbit_slots_spawn_orbit_child_b(struct Actor *obj);
void orbit_slots_orbit_step_c(struct Actor *obj);
void orbit_slots_orbit_step_d(struct Actor *obj);
void hold_then_orbit_b(struct Actor *obj);
void orbit_position_b(struct Actor *obj);
void finish_orbit_b(struct Actor *obj);
void enter_jump_arc_fall_a(struct Actor *obj);
void jump_arc_fall_a(struct Actor *obj);
void enter_jump_arc_fall_b(struct Actor *obj);
void jump_arc_fall_b(struct Actor *obj);
void finish_fall(struct Actor *obj);
void jump_orbit_finish_if_pose_visible_e(struct Actor *obj);
void dispatch_slot_spawn_ext(struct Actor *obj);
void end_action(struct Actor *obj);
s32 jump_orbit_setup_list_slot_a(struct Actor *obj);
s32 jump_orbit_setup_list_slot_b(struct Actor *obj);
void jump_orbit_start_jump_arc_a(struct Actor *obj);
void jump_orbit_start_jump_arc_b(struct Actor *obj);
void jump_orbit_arc_rise_a(struct Actor *obj);
void jump_orbit_arc_rise_b(struct Actor *obj);
void jump_orbit_arc_land_a(struct Actor *obj);
void jump_orbit_arc_land_b(struct Actor *obj);
void jump_orbit_finish_if_pose_visible_a(struct Actor *obj);
void jump_orbit_finish_if_pose_visible_b(struct Actor *obj);
void jump_orbit_spawn_orbit_child_a(struct Actor *obj);
void jump_orbit_step_a(struct Actor *obj);
void jump_orbit_step_b(struct Actor *obj);
void jump_orbit_hold_a(struct Actor *obj);
void jump_orbit_circle_a(struct Actor *obj);
void jump_orbit_spawn_orbit_child_b(struct Actor *obj);
void jump_orbit_step_c(struct Actor *obj);
void jump_orbit_step_d(struct Actor *obj);
void jump_orbit_hold_b(struct Actor *obj);
void jump_orbit_circle_b(struct Actor *obj);
void jump_orbit_end_b(struct Actor *obj);
void jump_orbit_end_a(struct Actor *obj);
void jump_orbit_end_action_if_pose_visible(struct Actor *obj);
s32 jump_orbit_setup_slot_spawn(struct Actor *obj);
s32 jump_orbit_dispatch_slot_pause_jump(struct Actor *obj);
void jump_orbit_dispatch_slot_spawn(struct Actor *obj);
s32 pause_jump_b(struct Actor *obj);
s32 pause_jump_a(struct Actor *obj);
void jump_orbit_jump_timer_arc_a(struct Actor *obj);
void jump_orbit_jump_timer_arc_b(struct Actor *obj);
void jump_orbit_start_jump_arc_c(struct Actor *obj);
void jump_orbit_start_jump_arc_d(struct Actor *obj);
void jump_orbit_arc_rise_c(struct HoldActor *obj);
void jump_orbit_arc_rise_d(struct HoldActor *obj);
void jump_orbit_arc_land_c(struct HoldActor *obj);
void jump_orbit_arc_land_d(struct HoldActor *obj);
void jump_orbit_finish_if_pose_visible_c(struct HoldActor *obj);
void jump_orbit_finish_if_pose_visible_d(struct HoldActor *obj);
void jump_orbit_spawn_orbit_child_c(struct HoldActor *obj);
void orbit_step_e(struct HoldActor *obj);
void orbit_wait_c(struct HoldActor *obj);
void hold_wait_a(struct HoldActor *obj);
void hold_orbit_circle_a(struct HoldActor *obj);
void hold_orbit_spawn_orbit_child_a(struct HoldActor *obj);
void orbit_start_a(struct HoldActor *obj);
void hold_countdown_a(struct HoldActor *obj);
void hold_wait_b(struct HoldActor *obj);
void hold_orbit_circle_b(struct HoldActor *obj);
void orbit_end_wait_b(struct HoldActor *obj);
void orbit_end_wait_a(struct HoldActor *obj);
void hold_release(struct HoldActor *obj);
s32 list_slot_start(struct HoldActor *obj);
s32 dispatch_slot_hold(struct HoldActor *obj);
void dispatch_slot_orbit(struct HoldActor *obj);
s32 slot_begin_a(struct HoldActor *obj);
s32 slot_begin_b(struct HoldActor *obj);
void timer_wait_a(struct HoldActor *obj);
void timer_wait_b(struct HoldActor *obj);
void hold_orbit_start_jump_arc_a(struct HoldActor *obj);
void hold_orbit_start_jump_arc_b(struct HoldActor *obj);
void hold_orbit_arc_rise_a(struct HoldActor *obj);
void hold_orbit_arc_rise_b(struct HoldActor *obj);
void hold_orbit_arc_land_a(struct HoldActor *obj);
void hold_orbit_arc_land_b(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_a(struct HoldActor *obj);
void hold_orbit_finish_if_pose_visible_b(struct HoldActor *obj);

#endif /* GUARD_HERO_BROS_ORBIT_H */
