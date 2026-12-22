#ifndef GUARD_ACTOR_FALL_STATES_H
#define GUARD_ACTOR_FALL_STATES_H

#include "global.h"

struct Actor;
struct TaskNode;

/* Drop, fall and spawn-child states of actors, including the aimed child trail and the recoil from a slot. */

void obj_drop_land_stop(struct Actor *obj);
void obj_drop_clamp_to_limit(struct Actor *obj);
void move_states_obj_pose_active_spawn_child(struct Actor *obj);
void obj_timed_spawn_child(struct Actor *obj);
void obj_timed_bounce_or_finish(struct Actor *obj);
void obj_drop_land_spawn_child(struct Actor *obj);
void obj_settle_step_land_slot69(struct Actor *obj);
void obj_fall_spawn_fx_then_finish(struct Actor *obj);
void obj_fall_spawn_fx_offscreen(struct Actor *obj);
void obj_spawn_aimed_child_pair(struct Actor *obj);
void obj_child_trail_update(struct Actor *obj);
void fx_task_tick_release(struct TaskNode *task);
s32 obj_slot_found_recoil(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_begin_fall_to_owner(struct Actor *obj);
void obj_begin_fall_to_owner_alt(struct Actor *obj);
void obj_pose_active_idle_arrive(struct Actor *obj);
void obj_float_offscreen_finish(struct Actor *obj);
s32 obj_slot_found_recoil_kids(struct Actor *obj, struct Actor *partner, s32 kind);
u32 sprite_state_chain_d(struct Actor *obj);
u32 step_goto_wait_free_dfa8(struct Actor *obj);
u32 step_goto_wait_free_dfd4(struct Actor *obj);
u32 step_goto_wait_free_e000(struct Actor *obj);
u32 obj_random_wait_free_pick(struct Actor *obj);
void obj_wait_free_then_df7c(struct Actor *obj);
void obj_wait_free_then_dfa8(struct Actor *obj);
void obj_wait_free_then_dfd4(struct Actor *obj);
void obj_wait_free_then_e000(struct Actor *obj);
void obj_action_d_pose_mode1_then_e02c(struct Actor *obj);
void obj_action_d_pose_mode1_then_e0b4(struct Actor *obj);
void obj_action_9_pose_mode1_then_e104(struct Actor *obj);
void obj_action_9_pose_mode1_then_e180(struct Actor *obj);
void obj_active_part_action_e_then_d43c(struct Actor *obj);
void obj_active_action_e_then_d090(struct Actor *obj);
void obj_active_spawn_then_e1fc(struct Actor *obj);
void obj_active_spawn_then_e278(struct Actor *obj);
void obj_active_drop_to_ground_then_cf58(struct Actor *obj);
void obj_active_action_b_then_e2b4(struct Actor *obj);
void obj_active_pair_action_c_then_e2f8(struct Actor *obj);
void obj_pose_active_idle_arrive_b(struct Actor *obj);

#endif /* GUARD_ACTOR_FALL_STATES_H */
