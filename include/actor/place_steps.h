#ifndef GUARD_ACTOR_PLACE_STEPS_H
#define GUARD_ACTOR_PLACE_STEPS_H

#include "global.h"

struct Actor;

/* Place-step actors: phase-based placements, approach and slide-fire states, random child throws and
 * placement moves. */

void place_parts_by_phase_then_wait(struct Actor *obj);
void spawn_phase_child(struct Actor *obj);
void approach_then_place_a(struct Actor *obj);
void slide_fire_then_finish(struct Actor *obj);
void approach_then_place_b(struct Actor *obj);
void slide_finish_then_fire(struct Actor *obj);
void place_steps_spawn_random_child(struct Actor *obj);
void slide_step_to_target(struct Actor *obj);
void periodic_spawn_step(struct Actor *obj);
void menu_cursor_place_step(struct Actor *obj);
s32 kind_place_or_finish(struct Actor *obj, struct Actor *owner, s32 kind);
void start_move_then_wait_slot(struct Actor *obj);
void timer_place_then_fire(struct Actor *obj);
void effect_timer_step(struct Actor *obj);
void pose_start_move_then_wait(struct Actor *obj);
void timer_place_then_fire_b(struct Actor *obj);
void loop_targets_then_move(struct Actor *obj);
void place_then_start_move(struct Actor *obj);
void drift_then_wait_index(struct Actor *obj);
void move_speed280_then_wait(struct Actor *obj);
void drift_back_then_index(struct Actor *obj);
void action_move_speed300_then_wait(struct Actor *obj);
void keep_index_then_wait(struct Actor *obj);
s32 lookup_part_then_wait(struct Actor *obj, struct Actor *partner, s32 kind);
s32 unlink_then_move_end(struct Actor *obj, struct Actor *partner, s32 kind);
void stop_when_pose_active_b(struct Actor *obj);
s32 lookup_part_b_then_prep(struct Actor *obj, struct Actor *partner, s32 kind);
s32 unlink_then_step_64c8(struct Actor *obj, struct Actor *partner, s32 kind);
void stop_when_pose_active_c(struct Actor *obj);
void pose_action7_place_then_move(struct Actor *obj);
void pose_action5_prep_then_effect(struct Actor *obj);
void phase_wait_idle(struct Actor *obj);
void child_gone_place_notify(struct Actor *obj);
void shrink_then_finish(struct Actor *obj);
void place_then_wait_slide_b(struct Actor *obj);
void place_then_wait_slide_a(struct Actor *obj);
s32 lookup_slot_place_finish(struct Actor *obj, struct Actor *partner, s32 kind);
void stop_when_pose_active_d(struct Actor *obj);
s32 step_to_anim_0a(struct Actor *obj);
s32 set_counter_by_owner_slot(struct Actor *obj);
s32 step_to_anim_0e(struct Actor *obj);
s32 set_anim_phase2_step(struct Actor *obj);
s32 set_anim_phase1_step(struct Actor *obj);
s32 set_anim_phase0_step(struct Actor *obj);
void set_anim_0a_notify_af(struct Actor *obj);
void set_anim_02_place_part(struct Actor *obj);
void set_anim_0e_next(struct Actor *obj);
void set_anim_by_phase_a(struct Actor *obj);
void set_anim_0f_start_wait(struct Actor *obj);
void set_anim_by_phase_b(struct Actor *obj);
void wait_phase_world_update(struct Actor *obj);

#endif /* GUARD_ACTOR_PLACE_STEPS_H */
