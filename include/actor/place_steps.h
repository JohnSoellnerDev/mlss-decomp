#ifndef GUARD_ACTOR_PLACE_STEPS_H
#define GUARD_ACTOR_PLACE_STEPS_H

#include "global.h"

struct Actor;
struct ActorObj;
struct PartnerObj;

/* Place-step actors: phase-based placements, approach and slide-fire states, random child throws and placement moves. */

void place_parts_by_phase_then_wait(struct ActorObj *obj);
void spawn_phase_child(struct ActorObj *obj);
void approach_then_place_a(struct ActorObj *obj);
void slide_fire_then_finish(struct ActorObj *obj);
void approach_then_place_b(struct ActorObj *obj);
void slide_finish_then_fire(struct ActorObj *obj);
void place_steps_spawn_random_child(struct ActorObj *obj);
void slide_step_to_target(struct ActorObj *obj);
void periodic_spawn_step(struct ActorObj *obj);
void menu_cursor_place_step(struct ActorObj *obj);
s32 kind_place_or_finish(struct ActorObj *obj, struct ActorObj *owner);
void start_move_then_wait_slot(struct ActorObj *obj);
void timer_place_then_fire(struct ActorObj *obj);
void effect_timer_step(struct ActorObj *obj);
void pose_start_move_then_wait(struct ActorObj *obj);
void timer_place_then_fire_b(struct ActorObj *obj);
void loop_targets_then_move(struct ActorObj *obj);
void place_then_start_move(struct ActorObj *obj);
void drift_then_wait_index(struct ActorObj *obj);
void move_speed280_then_wait(struct ActorObj *obj);
void drift_back_then_index(struct ActorObj *obj);
void action_move_speed300_then_wait(struct ActorObj *obj);
void keep_index_then_wait(struct ActorObj *obj);
s32 lookup_part_then_wait(struct ActorObj *obj, u32 a, u32 b);
s32 unlink_then_move_end(struct ActorObj *obj, struct PartnerObj *partner);
void stop_when_pose_active_b(struct ActorObj *obj);
s32 lookup_part_b_then_prep(struct ActorObj *obj);
s32 unlink_then_step_64c8(struct ActorObj *obj, struct PartnerObj *partner);
void stop_when_pose_active_c(struct ActorObj *obj);
void pose_action7_place_then_move(struct ActorObj *obj);
void pose_action5_prep_then_effect(struct ActorObj *obj);
void phase_wait_idle(struct ActorObj *obj);
void child_gone_place_notify(struct ActorObj *obj);
void shrink_then_finish(struct ActorObj *obj);
void place_then_wait_slide_b(struct ActorObj *obj);
void place_then_wait_slide_a(struct ActorObj *obj);
u32 lookup_slot_place_finish(struct ActorObj *obj, struct Actor *slot);
void stop_when_pose_active_d(struct ActorObj *obj);
s32 step_to_anim_0a(struct ActorObj *obj);
s32 set_counter_by_owner_slot(struct ActorObj *obj);
s32 step_to_anim_0e(struct ActorObj *obj);
s32 sub_0807680C(struct ActorObj *obj);
s32 sub_08076820(struct ActorObj *obj);
s32 sub_08076834(struct ActorObj *obj);
void set_anim_0a_notify_af(struct ActorObj *obj);
void set_anim_02_place_part(struct ActorObj *obj);
void set_anim_0e_next(struct ActorObj *obj);
void set_anim_by_phase_a(struct ActorObj *obj);
void set_anim_0f_start_wait(struct ActorObj *obj);
void set_anim_by_phase_b(struct ActorObj *obj);
void wait_phase_world_update(struct ActorObj *obj);

#endif /* GUARD_ACTOR_PLACE_STEPS_H */
